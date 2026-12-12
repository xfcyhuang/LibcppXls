# LibcppXls 代码审查修复记录

- 审查日期：2026-10-24
- 审查范围：`src/core/`、`src/reader/`、`src/writer/`、`Test/`、`Script/`、`CMakeLists.txt` 全量
- 基线：8/9/10 已修复（见第四轮修复）；1–7 见下，均未再报
- 验证：三编排（基线 / ASan+UBSan / 硬化）ctest 58/58 全绿，零 warning

## 修复的问题

1. **BOUNDSHEET（`biff.cpp`）**：BIFF5 空名（`cch=0`，体 7 字节）记录被丢弃，工作表条目丢失、索引错位。门槛改为版本相关，新增回归用例 `boundsheet5_empty_name`。
2. **FONT（`biff.cpp`）**：BIFF5 空名（体 15 字节）字体记录被丢弃。门槛改为版本相关，新增回归用例 `font5_empty_name`。
3. **FORMAT（`biff.cpp`）**：BIFF5 空串（体 3 字节）格式记录被丢弃。门槛改为版本相关，新增回归用例 `format5_empty_name`。

三案修复后与 xlrd 2.0.2 对拍 1:1 一致。其余（内存安全、规范符合性、依赖选型）复核无新问题。

## 第二轮（同日）

按 `code_review_plan.md` 四阶段全量复审 `src/`。14 维度扫描与边界穷举仅产出 1 个 MINOR，BLOCKER/CRITICAL 为 0，审查收敛。

4. **单元格覆写残留字段（`biff.cpp` `parse_worksheet`）**：同一 `(row,col)` 出现多条单元格记录（仅畸形/拼接文件）时，后写记录只覆盖 `e_id/u2_xf/fp8_value`，不清 `opt_str` 等旧值；`cell_text` 先查 `opt_str`，BLANK/NUMBER 单元格输出残留旧文本。修复：新增 `fn_reset` 清值字段（`opt_str/u4_sst/fp8_value/b_bool/b_err`），九个单元格记录分支（NUMBER/RK/MULRK/MULBLANK/BLANK/LABELSST/LABEL+RSTRING/BOOLERR/FORMULA）入库前统一重置；MERGEDCELLS 与 STRING 分支不重置（前者仅补 span，后者为公式串的合法写入）。新增回归用例 `cell_overwrite`（LABEL→NUMBER、LABEL→BLANK、NUMBER→LABEL 三组合验证 `cell_text` 输出）。验证：三编排（基线 / ASan+UBSan / 硬化）ctest 42/42 全绿，零 warning。

## 第三轮（同日）

按 `code_review_plan.md` 四阶段全量复审 `src/`，对照 `../cpp26.md` 规范。14 维度扫描 + 边界穷举产出 1 CRITICAL + 1 MAJOR + 1 MINOR，全部修复。

5. **[CRITICAL] BIFF8 压缩字符串未按码页解码（`biff.cpp`）**：BIFF8 非 Unicode 字符串（flags bit0=0）一律按 Latin-1 解码：`read_xl_string` 8-bit 分支用 `latin1_push`，BOUNDSHEET/FONT/FORMAT/LABEL/STRING 五处 BIFF8 8-bit 分支用 `decode_latin1_span`。0x80–0x9F 字节（弯引号 0x92、欧元 0x80 等）输出 C1 控制符而非 cp1252 映射（0x92 应为 U+2019）。依据 [MS-XLS] §2.5.293（fHighByte=0 按 CODEPAGE 记录码页解码）与 xlrd 实现（默认 `cp1252`）；synth 语料纯 ASCII 故此前未暴露。修复：`core/text` 新增 `ansi_push(str, ch, codepage)`（1252 查 `karr_cp1252_high`，否则恒等，`decode_8bit_span` 改为复用之）；`read_xl_string` 增加 `u2_codepage` 参数，SST 调用点传 `wb.u2_codepage`；五处 `decode_latin1_span` 改 `decode_8bit_span(..., wb.u2_codepage)`。新增回归用例 `sst_cp1252_compressed`（SST 压缩串 0x92 → U+2019；BOUNDSHEET 8-bit 名 0x80 → U+20AC）。
6. **[MAJOR] 空表幻影行/列（`biff.cpp` `parse_worksheet`）**：无任何 ROW/单元格/MERGE 记录的合法空 worksheet，末尾无条件 `resize(ku2_maxrow + 1)` 产出 1 幻影行，`worksheet_col_count` 恒 `u2_maxcol + 1` 产出 1 列；xlrd 基准为 0×0，csv_dump 多打一行空行。修复：`Worksheet` 新增 `bool b_empty{true}`，ROW 记录、单元格记录预扫描、有效 MERGE 区间三处置 false；末尾 resize 与 `worksheet_col_count` 均以 `b_empty` 门控（空则 0 行 0 列）。内容推导维度语义（`dims_extent`、`grid_sparse`、`merge_fullcol/row`、`blank_cell`）不变。新增回归用例 `empty_sheet`。
7. **[MINOR] 公式串 pending 跨覆写残留（`biff.cpp` `parse_worksheet`）**：FORMULA 串结果置 `b_pending_string` 后，若同坐标先被其他单元格记录覆写、迟到的 STRING 记录仍按残留坐标经 `fn_find` 写 `opt_str`，BLANK/NUMBER 单元格输出旧公式串（仅畸形文件）。修复：单元格记录预扫描块统一 `b_pending_string = false`（FORMULA 自身在其 case 分支随后重置，时序不变）。新增回归用例 `formula_string_interleave`。

规范符合性复核（风格项，不入缺陷表）：`OpenMode::eFull/eFastRead` 枚举值命名与部分局部变量前缀（`wb/ws/p/cur` 等）与 `../cpp26.md` 命名约定有出入，维持现状不阻塞。其余维度（生命周期/UB/所有权/容器失效/并发/异常/整数/移动/浮点/模板/C++26 专项/性能）未发现问题。

验证：三编排（基线 / ASan+UBSan / 硬化）ctest 48/48 全绿（45 单测 + unit_all + xlrd 对拍 + synth 对拍），零 warning。上轮（第二轮）新增 1 MINOR，本轮修复 1 CRITICAL + 1 MAJOR + 1 MINOR 后收敛。

## 第四轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`（重点新增 `src/writer/`、`src/core/cell.hpp`），对照 `../cpp26.md` 规范。14 维度扫描 + 边界穷举产出 1 CRITICAL + 2 MINOR。

8. **[CRITICAL] mini 流路径 CFB 头 csectMiniFat 恒写 0（`writer/cfb.cpp` build_cfb 头组装）**：头偏移 60（first mini FAT sector）正确写入后直接 `resize(68)`，偏移 64（csectMiniFat）被隐式清零；当 Workbook 流 < 4096 字节（b_mini 路径，实际 kst_minifat ≥ 1）时产出非法 CFB。触发实证：单表单单元格 workbook（流 3072 字节）经 write_workbook_bytes 生成后，头偏移 64 读出 0 而实际 mini FAT 扇区数为 1；xlrd 2.0.2 `open_workbook` 直接 `AssertionError`（compdoc.py：`nsecs = SSAT_tot_secs` 取该字段为 0，链头 sid=1 ≠ EOCSID）。自有读取器不读该字段故单测全绿（57/57），xlrd 对拍仅覆盖 ≥4096 大流路径（fixture 流 11264 字节），缺陷被自洽掩盖。依据 [MS-CFB] §2.2：csectMiniFat MUST 等于 mini FAT 链扇区数。最小修复：`head.u4(kst_minifat > 0 ? ku4_minifat_start : ku4End)` 之后链式补写 `.u4(static_cast<std::uint32_t>(kst_minifat))` 再 `resize(68)`；并建议对拍脚本补一个 <4096 流用例。
9. **[MINOR] WINDOW1 itab 截断（`writer/biff.cpp` serialize_globals）**：`static_cast<std::uint16_t>(vec_names.size() - 1)` 在 sheet 数 > 65536 时回绕（BOUNDSHEET lbPlyPos 的 u4 截断同理，>4GB 流才触发）。无容量上限校验，超限时产出错误活动页索引/错位偏移。建议 serialize_sheet 同级加 sheet 数上限（如 255）校验。
10. **[MINOR] sheet 名唯一性未校验（`writer/biff.cpp` write_workbook_bytes）**：仅校验长度 1–31 UTF-16 单元，未查重与非法字符（`:\/?*[]`）；同名 sheet 产出 Excel 判为损坏需修复的文件。建议查重后返回 kInvalid。

其余维度（生命周期/UB/所有权/容器失效/并发/异常/整数/移动/浮点/字符串/模板/C++26 专项/性能）未发现问题。writer 侧边界穷举（空表、单元素、col=255/256、倒序 merge、1027 拆分、4095/4096 阈值、同名坐标去重末胜、标签 4107/4108 上限、7MB+ DIFAT 路径推演）除上述 #8 外均正确。

验证：基线编排 ctest 57/57 全绿（52 单测 + unit_all + xlrd/synth/write 三对拍）；#8 以独立探针程序实证（xlrd 拒绝、字段值 0 vs 实际 1）。规范符合性复核（风格项，不入缺陷表）：`OutBytes` 带成员函数与「自由函数编码」条有出入、局部变量 `wb/ws/range/cell/out` 等无类型前缀，维持既有基线立场不阻塞；`import std;`、无 try/catch、无 C 风格转换、无函数指针、无注释、to_chars 用法均合规。

上轮（第三轮）新增 1 CRITICAL + 1 MAJOR + 1 MINOR（已修复入基线）；本轮新增 1 CRITICAL + 2 MINOR，未收敛。

### 第四轮修复（同日）

8–10 全部修复：

- **#8 [CRITICAL] csectMiniFat 恒 0**：`writer/cfb.cpp` 头组装在 mini FAT 起始扇区（偏移 60）之后链式补写 `.u4(static_cast<std::uint32_t>(kst_minifat))`（偏移 64）再 `resize(68)`；大流路径 kst_minifat=0 行为不变。新增回归用例 `write_cfb_minifat_count`（断言偏移 60 ≠ ENDOFCHAIN 且偏移 64 == 1，并 mini 路径回读对拍）。`Test/write_demo.cpp` 增加可选第二参数输出 <4096 流的 mini 产物；`Script/check_write_xlrd.py` 对拍脚本随之新增 mini.xls 用例——xlrd 2.0.2 `open_workbook` + `cells_agree` 全格对拍通过（修复前该用例即 AssertionError，直接锁定回归）。
- **#9 [MINOR] sheet 数无上限**：`writer/biff.cpp` 新增 `kst_sheet_count_max = 255`，`write_workbook_bytes` 超限返回 `kInvalid`（"too many sheets"），itab/lbPlyPos 截断路径一并封死。用例并入 `write_validation`（256 表拒绝）。
- **#10 [MINOR] sheet 名未查重/未滤非法字符**：`write_workbook_bytes` 以 `std::set<std::u16string>` 查重（编码后比对，与文件内实际存储名一致），`find_first_of(":\\/?*[]")` 拒绝非法字符（ASCII 字节级检查，UTF-8 多字节序列不含 ASCII 字节故无误伤）。用例并入 `write_validation`（"a/b"、双 "S" 拒绝）。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 58/58 全绿（53 单测 + unit_all + xlrd/synth/write 三对拍），重编译零 warning。审查已收敛，可结束。

## 第五轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`，重点复核第三轮 #5 修复的正确性。14 维度扫描 + 边界穷举产出 1 CRITICAL + 2 MINOR。

11. **[CRITICAL] BIFF8 压缩串误按码页解码（第三轮 #5 方向性错误）**：#5 把 BIFF8（fHighByte=0）压缩串也改成按 `wb.u2_codepage` 解码（cp1252 查表），并新增回归用例锁定。实证 xlrd 2.0.2 对 BIFF8 压缩串**恒 Latin-1**（`biffh.py` `unpack_unicode`/`unpack_unicode_update_pos` 8-bit 分支硬编码 `latin_1`，注释明言压缩串按 Latin-1 读），码页仅作用于 BIFF5 `unpack_string`（`book.py`）；[MS-XLS] 压缩串语义同为零扩展 UCS-2（不按 ANSI 码页）。#5 引据「xlrd 默认 cp1252」系误读（那是 BIFF5 且需 CODEPAGE 显式声明时的行为）。触发：BIFF8 文件（默认码页）压缩串含 0x80–0x9F 字节——探针文件实证同一文件 sheet 名本库 U+20AC vs **xlrd U+0080**、SST 串 0x92 本库 U+2019 vs **xlrd U+0092**，与 1:1 对拍硬门槛直接冲突，且与架构登记自述矛盾（#5 改码背离了该正确表述）。修复：`read_xl_string` 去 `u2_codepage` 参数、8-bit 分支改 `latin1_push`（SST 仅存在于 BIFF8）；BOUNDSHEET/FONT/FORMAT/LABEL/STRING 五处 BIFF8 8-bit 分支改 `decode_latin1_span`；BIFF5 分支维持码页语义不动。回归用例 `sst_cp1252_compressed` 更名 `biff8_latin1_compressed` 并翻正期望（0x80 → U+0080、0x92 → U+0092）。修复后探针复验：sheet 名与 A1 单元格内容与 xlrd 逐码位一致。
12. **[MINOR] BIFF5 无 CODEPAGE 默认码页与基准不符**：`Workbook::u2_codepage` 原默认 1252，xlrd 对无 CODEPAGE 记录的 BIFF 文件默认 `iso-8859-1`（`book.py` `derive_encoding`），0x80–0x9F 窗口分歧。修复：默认值改 0（`ansi_push` 对非 1252 恒等，即 Latin-1），CODEPAGE 记录显式声明时行为不变。新增回归用例 `biff5_nocodepage_latin1`（0x92 → U+0092，且 `u2_codepage == 0`）。
13. **[MINOR] 公式串结果缺 STRING 记录输出 "0"**：FORMULA 特殊结果 kind=0 置 `b_pending_string` 后，若 STRING 记录缺失（畸形文件），该格无 `opt_str` 且 `fp8_value` 已复位 0.0，`cell_text` 落数值分支输出 `"0"`；xlrd 对同构输入置空文本格输出 `""`。修复：kind=0 分支同步 `p->opt_str = std::string{}`（迟到 STRING 仍按 #7 语义覆写，`formula_string_interleave` 用例不受影响）。新增回归用例 `formula_string_missing`（断言空文本 + `b_quoted`）。

其余维度（生命周期/UB/所有权/容器失效/并发/异常/整数/移动/浮点/模板/C++26 专项/性能）未发现问题。writer 侧复核（cfb 头偏移、FAT/DIFAT 不动点、mini/DIFAT 路径、255 表上限、查重、4107 上限）均正确。错误格 `"#ERR"` 文本经 `cross_check_xlrd.py:109` 对 `XL_CELL_ERROR` 显式归一，属工具既定语义，不报。

### 第五轮修复（同日）

11–13 全部修复（见上）。验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 60/60 全绿（56 单测 + unit_all + xlrd/synth/write 三对拍），重编译零 warning；#11 以独立探针程序与 xlrd 2.0.2 逐码位对拍复验通过（修复前即分歧，修复后一致）。上轮新增 0，本轮新增 1 CRITICAL + 2 MINOR 已全部修复。审查已收敛，可结束。

## 第六轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2543 行），对照 `../cpp26.md` 规范。契约推断 + 14 维度扫描 + 边界穷举产出 0 BLOCKER + 0 CRITICAL + 2 MINOR。

14. **[MINOR] `build_cfb` 流名无长度校验（`writer/cfb.cpp` dir_entry）**：公开接口 `build_cfb(str_stream_name, ...)` 对流名零校验。`dir_entry` 组装时名字区 `ent.vec.resize(64)` 静默截断超长名（>31 个 UTF-16 单元，含 UTF-8 输入经 `encode_utf16` 后的代理对场景），随后仍写 `cch=(n+1)*2 > 64`，产出自相矛盾的非法 CFB（读取侧 `load_ole` 以 `ku2_name_len > 64` 拒载，自产文件读不回）；空名同理（cch=2，违反 [MS-CFB] 目录项名 ≥1 字符）。签名返回裸 `std::vector<std::byte>` 无错误通道，调用方无从得知。触发：`build_cfb("0123456789012345678901234567890X", data)`。内部唯一调用点传 "Workbook"（8 单元）不受影响，属接口防御缺口（计划反噪音规则 4 场景）。建议：入口处校验 `encode_utf16` 后 1–31 单元，非法时返回空 vector 或改 `Result`。
15. **[MINOR] `fn_store` 逆序列插入 O(n²)（`reader/biff.cpp` parse_worksheet）**：快路径仅覆盖列号递增（`back().u2_col < ku2_col`）；整行按列号降序写入的单元格（单条 RK/LABEL 记录逐个降序，合法 BIFF 无顺序强制）逐次触发 `lower_bound` + 首位 `insert`，单行 n 个单元格产生 n²/2 次 Cell（约 64 字节含 optional<string>）搬移。触发：构造单行 65536 格降序文件，约 2×10⁹ 次元素搬移、百 GB 级内存流量，秒级到分钟级停顿（crafted-DoS 面）。正常 Excel 产物列号递增不受影响。建议：检测到连续逆序（如降序计数超阈值）时先收集该行剩余记录再排序入库。

其余维度结论：生命周期/悬垂、UB、所有权、容器失效（`fn_store` 迭代器使用即期、无跨调用持有）、并发（单线程无共享）、异常安全（无 try/catch，bad_alloc 直传终止符合项目错误策略）、整数（全部窄化显式 static_cast，u16 上下文核验 maxcol+1=256、col_last+1=256、itab≤254、cch≤4107 均不回绕）、移动（moved-from `vec_data`/`ole` 不再读）、浮点（bit_cast/to_chars 正确）、字符串编码（encode_utf16 过长/代理/截断路径核验全通过；0xF5–0xF7 lead 经 >0x10FFFF 拒绝）、错误处理（[[nodiscard]] 全覆盖、short read/write 均查）、模板/编译期、C++26 专项（未用 execution/contracts/simd，无占位符 `_` 误用）均未发现问题。边界穷举（空输入/单元素/SIZE_MAX/零/越界±1/负数/重复/中断/IO/状态机）除上述两项外全部通过；reader 侧全部 `u*_at` 调用点偏移边界逐处核验无越界。writer CFB 头 76 字节逐偏移复核（含 #8 修复后偏移 60/64）、DIFAT 109+127 布局、mini 路径 root start/size 与读取侧对拍一致。

规范符合性复核（风格项，不入缺陷表）：`OutBytes` 成员函数、`eFull/eFastRead` 枚举值、局部变量无类型前缀——维持第三/四轮既有基线立场不阻塞；`import std;`、无注释、无 try/catch、无 C 风格转换、无函数指针、无裸 new/delete、to_chars/to_string→print 选型均合规。

验证：基线编排 ctest 60/60 全绿。上轮（第五轮修复后）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 2 MINOR。审查已收敛，可结束。

### 第六轮修复（同日）

14–15 全部修复：

- **#14 [MINOR] `build_cfb` 流名无校验**：`build_cfb` 签名改为 `core::Result<std::vector<std::byte>>`（错误通道符合规范「错误一律返回值传播」），入口以 `encode_utf16` 编码结果校验 1–31 UTF-16 单元，越界（含空名）返回 `kInvalid`（"stream name length out of range"）。唯一内部调用点 `writer/biff.cpp` 类型直配无需改；`kst_name_units_max=31` 常量与 `writer/biff.cpp` 表名单上限对齐。新增回归用例 `cfb_name_validation`（32 单元名拒绝、空名拒绝、合法名产出 2560 字节 mini 路径 CFB）。
- **#15 [MINOR] `fn_store` 逆序插入 O(n²)**：`parse_worksheet` 引入延迟行机制——行内列号乱序的首次真插入（非同坐标覆写）将该行置入延迟态（`map_pend`：`unordered_map<u16, vector<PendCell>>`），此后该行所有写入 O(1) 尾 append（`PendCell{u2_col, b_span, cell_value}`，合并锚点以 `b_span` 标记）；正常文件（列号递增）路径不变。记录循环结束后统一归并：每延迟行 `stable_sort` 后与主行向量按列线性归并，同坐标取值字段末胜（值条目取最后一条）、span 字段取最后 `b_span` 条目、无 `b_span` 时继承主行同坐标 span（延迟化前 in-place 写入的 span 保留）；`fn_find`（STRING 记录）补扫延迟行取最后值条目。语义与旧实现逐项等价：同坐标覆写末胜（#4）、merge span 跨覆写保留（fn_reset 不清 span）、公式串 pending 跨覆写清零（#7）、缺失 STRING 输出空文本（#13）均不变。最坏复杂度从 O(n²) 元素搬移降为 O(n log n) 排序。新增回归用例 `cell_descending_row`（单行列号 5→0 降序 NUMBER×6，验证顺序、末胜值与列数）与 `cell_deferred_semantics`（主行插入→merge span in-place→乱序插入触发延迟→延迟行 merge/重复坐标/公式串 STRING 全路径，验证 col0=1 span 1×4、col1=4 span 1×2、col2=2、col4="D"、col5=5）。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 63/63 全绿（59 单测 + unit_all + xlrd/synth/write 三对拍），重编译零 warning。`build_cfb` 调用点全量核查仅 `writer/biff.cpp` 与新测试。

## 第七轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2635 行），对照 `../cpp26.md` 规范。契约推断 + 14 维度扫描 + 边界穷举产出 1 CRITICAL。

16. **[CRITICAL] `fn_find` 主行优先与延迟行归并"值末胜"语义相反（`reader/biff.cpp` parse_worksheet）**：第六轮 #15 引入延迟行机制后，归并语义为延迟值条目末胜、主行同坐标格被弃；`fn_find`（STRING 记录寻址）却先查主行、后查延迟行。触发：主行已有 (row,col) 格、该行随后转入延迟态、同坐标再来一条值记录（如 FORMULA kind=0）且迟到 STRING 跟上——STRING 写入即将被归并丢弃的主行格，幸存的延迟格公式串丢失，`cell_text` 输出空文本（xlrd 对同构输入输出公式串结果）。实证：探针文件（LABEL+RK×2 触发延迟+FORMULA kind=0+STRING）修复前 c0 输出 `[]`、修复后 `[X]`；单测用例对旧 `fn_find` 复跑失败（`col0 text []`）、对修复后通过，锁死回归。修复：`fn_find` 改为先扫延迟行取最后值条目（与归并 p_val 优先一致），未中再落主行 lower_bound；仅延迟 span 条目或纯主行场景行为不变（`cell_deferred_semantics`、`cell_descending_row`、`formula_string_interleave`、`formula_string_missing` 用例不受影响）。新增回归用例 `deferred_string_wins`（LABEL 主行 + RK 乱序触发延迟 + 同坐标 FORMULA kind=0 + 迟到 STRING，断言 col0=kFormula、"X"、quoted、3 格 6 列）。

其余维度结论：生命周期/悬垂（`fn_pend_add` 返回指针仅当条使用、STRING 经坐标寻址不持指针跨记录）、UB（`u*_at` 调用点偏移边界逐处复核、MULRK/MULBLANK `kst_off` 上界核验、`rk_to_double` 算术移位 C++20 起定义明确且配 `-fwrapv`）、所有权、容器失效（`map_pend` 无跨变更迭代器持有）、并发（单线程无共享）、异常安全（无 try/catch，bad_alloc 直传符合项目错误策略）、整数（writer `rec` 各记录体上界 8228 < 65536、ROW `col_last+1`≤256、`lbPlyPos` u4 截断为 #9 已明示接受的 >4GB 残留不再报）、移动（`vec_out`/`cell_out` move 语义正确）、浮点（`to_chars` 48 字节缓冲充足）、字符串编码（BIFF5/7 LABEL 布局经 `Test/files/biff5-label-records.xls` 真实 BIFF7 文件与 xlrd 2.0.2 1:1 对拍实证）、错误处理、模板/编译期、C++26 专项（无 execution/contracts/simd/占位符使用）、性能（`fn_find` 延迟行扫描线性于该行延迟条目数、仅 STRING 记录触发）均未发现问题。writer 侧边界穷举（空表/单元素/col 255/倒序 merge/1027 拆分/4095/4096 阈值/255 表上限/查重/非法字符/mini 路径/DIFAT 不动点）复核全部通过。

规范符合性复核（风格项，不入缺陷表）：维持第三至六轮既有基线立场（`OutBytes` 成员函数、`eFull/eFastRead` 枚举值、局部变量前缀）；`import std;`、无注释、无 try/catch、无 C 风格转换、无函数指针、无裸 new/delete、`to_chars` 选型均合规。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 64/64 全绿（60 单测 + unit_all + xlrd/synth/write 三对拍），重编译零 warning。#16 以探针程序（修复前后对比）与单测旧实现复跑双重实证。上轮（第六轮修复后）新增 0，本轮新增 1 CRITICAL（#15 修复引入的回归），已修复。审查已收敛，可结束。

## 第八轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2635 行），对照 `../cpp26.md` 规范。契约推断 + 14 维度扫描 + 边界穷举 + xlrd 实证，产出 0 BLOCKER + 0 CRITICAL + 1 MINOR。

17. **[MINOR] writer WINDOW1 尾部三字段错位、WINDOW2 体长不符（`writer/biff.cpp` serialize_globals/serialize_sheet）**：WINDOW1 体写 20 字节（规格 18）：偏移 14（ctab 槽）写 `vec_names.size()-1`（单表文件 ctab=0，规格为选中 tab 数 ≥1）、偏移 16（wWindowRatio 槽）写 1、尾部多写 u2(0x0258)（标准比值 600 落到规格外）；WINDOW2 体写 16 字节（BIFF8 规格 18）。自 reader 读 offset 10 itabCur=0 与本库自洽；xlrd 2.0.2 完全不解析 WINDOW1/WINDOW2（源码无处理分支），故对拍/单测不可见；Excel 严格校验面未实证（字体 FONT/XF 布局经 xlrd formatting_info=True 实证全兼容：font_list 含 Arial/height 200/weight 400、xf_list 16，非缺陷）。建议：WINDOW1 改 `.u2(0).u2(0).u2(1).u2(0x0258)` 收尾并去尾部 u2（18 字节、ctab=1）；WINDOW2 对齐 [MS-XLS] §2.4.348 18 字节；如需 Excel 兼容背书，补一次 Excel 打开验证。

其余维度结论：生命周期/悬垂（`fn_store`/`fn_find` 返回指针当条使用不跨变更、`load_workbook` ole 容器释放后无引用、StrSource span 生存期覆盖解析全程）、UB（`u*_at` 调用点边界复核、MULRK/MULBLANK `kst_off` 上界式恒真核验、`rk_to_double` C++20 算术移位定义明确、`bit_cast` 无严格别名违规）、所有权（无裸 new/delete、Cell* 非拥有游标）、容器失效（`map_pend` rehash 不影响 `vec_rows` 引用、归并前无跨插入持迭代器）、并发（单线程无共享可变态）、异常安全（无 try/catch、bad_alloc 直传符合项目策略、`write_file_bytes` close 后查态）、整数（窄化全显式、colMac=col+1≤256、cch≤4107 体 8223<8228、`vec_names.size()-1` 前置非空校验、lbPlyPos >4GB 为 #9 已接受残留）、移动（moved-from `ole.vec_data`/临时 `wb` 不再读）、浮点（bit_cast/to_chars 正确、bool 格 fp8 恒 0.0/1.0）、字符串编码（`encode_utf16` 过长/代理/0xF5–0xF7 lead 拒绝路径复核、`decode_utf16_span` 代理对/悬空半对边界正确、BIFF5/7 LABEL 经真实 BIFF7 文件对拍、SST 压缩串恒 Latin-1 与 xlrd 一致、`ansi_push` 码页 0 恒等）、错误处理（[[nodiscard]] 全覆盖、write 校验链完整：表数/表名/非法字符/merge 逆序/列界/串长）、模板/编译期、C++26 专项（未用 execution/contracts/simd/inplace_vector/占位符，`import std;` 合规、CMake `-std=c++26 -Wall -Wextra -Wpedantic -O2 -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections` 合规）均未发现问题。

边界穷举（新增核验点）：SST unique=0/cch=0/代理对跨界 CONTINUE/8↔16 位切换标志字节、`rec_next` 恰好对齐流尾、MULRK first>last 零迭代、MERGEDCELLS count=0、`fn_store` maxrow/maxcol 先于入库更新故门槛恒真（防御性）、writer 空表 DIMENSIONS 全 0、col=255 colMac=256、label 恰 4107 单元体 8223、CFB 0 字节流 mini 路径 kst_mini=1、4095/4096 阈值、DIFAT 不动点收敛——全部通过。

验证：ASan+UBSan 编排 ctest 64/64 全绿复跑确认当前工作树状态；xlrd 2.0.2 写路径实证（cells 对拍 PASS + font/xf 格式记录 formatting_info=True 实证）。上轮（第七轮修复后）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 1 MINOR。审查已收敛，可结束。

### 第八轮修复（同日）

- **#17 [MINOR] WINDOW1/WINDOW2 布局**：以 6 个真实 Excel 产物（`Test/files/*.xls`）逐字节取证——WINDOW1 恒 18 字节（grbit=0x0038、itabCur∈{0,1}、itabFirst=0、**ctab=1**、wWindowRatio=0x01F4/0x0258）；WINDOW2（BIFF8）恒 18 字节（grbit、rwTop=0、colLeft=0、第 4 字段 **0x0040**、其余 0）。修复：`writer/biff.cpp` serialize_globals WINDOW1 收尾改 `.u2(0).u2(0).u2(1).u2(0x0258)`（18 字节，ctab=1、ratio=600；顺带消灭 `vec_names.size()-1` 截断面，itabCur=0 与 reader offset 10 语义不变）；serialize_sheet WINDOW2 改 9×u2=18 字节且第 4 字段 0x0040（原 u4(0x38) 字段值与长度均错）。新增回归用例 `write_window_records`（CFB 产物内定位 `3D 00 12 00`/`3E 02 12 00` 记录头，断言 WINDOW1 itabCur=0/ctab=1/ratio=0x0258、WINDOW2 体 18 字节含 0x0040；单表 workbook 内容受控无模式碰撞）。CMake 测试表同步补注册。

验证：三编排（基线 build 新配置 / ASan+UBSan build-asan / 硬化 build-hard）ctest 65/65 全绿（61 单测含新增 + unit_all + xlrd/synth/write 三对拍），重编译零 warning。上轮新增 1 MINOR 已修复。审查已收敛，可结束。

## 第九轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2847 行），对照 `../cpp26.md` 规范，重点为 b4a2089 快速保存增量（`writer/biff.cpp` 单缓冲直写与尺寸预算、`writer/cfb.cpp` 流所有权接管与总扇区预算、`core/text.cpp` `encode_utf16_to` 复用编码）。契约推断 + 14 维度扫描 + 边界穷举产出 **0 新增问题**。

关键核验点：

- **单缓冲回填正确性**（`write_workbook_bytes`）：`vec_positions` 先记值后追加（值拷贝非引用，中途 vector 扩容无悬垂）；`serialize_sheet` 任意校验失败（倒挂合并/列越界/内联串超长）整缓冲丢弃，无半成品逃逸；globals 定长公式 448 + Σ(12+2·码元) 与 `serialize_globals` 逐项算术核验一致（BOF 8 + WINDOW1 22 + FONT 30 + XF 16×24=384 + EOF 4 = 448），运行时不变量守卫兜底。
- **`eFastWrite` 契约**：跳过逐项校验、乱序报 `kInvalid`、已序去重末胜与 `eFull` 字节一致——均为既定设计并由 `write_fast_parity`/`write_fast_unsorted`/`write_fast_no_validate` 用例锁定，按基线规则不再报；fast 模式下 col>255、串超 4107 等非法输入落盘属「调用方保证」契约面。
- **尺寸预算**：`st_est` 不含 ROW 记录（每行 20 字节），最多低估 20×行数触发一次倍增扩容，正确性无影响、性能不显著，不报；merge 记录开销 6/条与 8/区间精确；label 实际 13+2n ≤ 预算 20+2×UTF-8 字节数。
- **`build_cfb`**：`kst_total` 预算逐项精确（头 512 + dir + miniFAT + store + DIFAT + FAT）；扇区不动点循环单调有界必收敛；mini 路径 root start/size、mini 单元链 0→…→END 覆盖全部 store×8 单元、0 字节流（kst_mini_units=1）自洽；`dir_entry` 名区 (n+1)×2 ≤ 64 由入口 1–31 单元校验保证（#14 修复态）；头偏移 60/64（#8 修复态）复核。
- **reader/core 复核**：`u*_at` 全调用点边界、MULRK/MULBLANK `kst_off+6 > sp.size()-2` 上界式恒真核验、延迟行归并与 `fn_find` 语义（#15/#16/#16 修复态）不变、SST CONTINUE 链推进、`fat_chain` 环路上限、`sector_span` u64 偏移无溢出、`cell_text` 48 字节 to_chars 缓冲充足。
- **边界穷举**：空表/单格/同坐标重复（末胜）/乱序（full 回落 stable_sort）/col=255 与 65535/0-4095-4096 CFB 阈值/1027 拆分边界/4107 串上限（体 8223 < 8228）/31 单元名/255 表/DIFAT 不动点（109+127 布局）/first>last MULRK 零迭代——除上述两项不报项外全部通过。
- **规范符合性**：`import std;`、代码文件无注释、无 try/catch、命名转换、`[[nodiscard]]` 全覆盖、`to_chars` 选型、无函数指针、无裸 new/delete 均合规；既有基线立场（`OutBytes` 成员函数、`eFull/eFastWrite` 枚举值、局部变量前缀）维持不阻塞。

验证：基线编排重建 ctest 68/68 全绿（本机复跑）。上轮（第八轮修复后）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 0 MAJOR / 0 MINOR。**审查已收敛，可结束。**

## 第十轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2835 行），对照 `../cpp26.md` 规范，重点为未提交的字体读写增量（`WriteFont`/`WriteCell::u2_font`、`FontInfo` 扩字段、`cell_font`、FONT 全字段序列化、XF `max(16,N)`/`ifnt=min(i,N-1)`、globals 尺寸公式改式）。契约推断 + 14 维度扫描 + 边界穷举产出 **1 MINOR**。

18. **[MINOR] 字体表无数量上限，XF ifnt u16 回绕（`writer/biff.cpp` serialize_globals）**：`vec_fonts.size()` 无上限校验（表数有 255 上限、表名有 31 单元上限，字体仅校验名字 ≤255 单元与格索引越界）。`xf.u2(static_cast<u16>(std::min(st_x, kst_fonts - 1)))` 在 N > 65536 时 ifnt 回绕。探针实证：70000 字体经 `write_workbook_bytes`（eFull）成功写出 3930112 字节文件（无任何报错），读回 `vec_xfs.size()=70000`，`xf[65536].u2_font=0`（应 65536）、`xf[69999].u2_font=4463`——自产文件 XF 表映射错误字体，自读自洽掩盖（同 #8 csectMiniFat 掩理），xlrd 同样读回绕值。触发：`wb.vec_fonts` 含 >65536 条（程序化构造，真实 Excel 远低于此——BIFF XF 实际上限 4096 量级，字体上限更低）。依据：维度 G 窄化回绕 + 契约（写出文件应自洽，`ifnt` 字段语义为字体索引）。最小修复（对齐 `kst_sheet_count_max` 先例）：

   ```cpp
   constexpr std::size_t kst_font_count_max = 4096;
   if (wb.vec_fonts.size() > kst_font_count_max) {
     return core::fail(core::ErrorCode::kInvalid, "too many fonts");
   }
   ```

   （入口 `write_workbook_bytes` 表数校验后；上限取 4096 或 65536 均封死回绕面，4096 顺带对齐 BIFF XF 实际容量。）

其余维度结论：生命周期/悬垂（`cell_font` 返回非拥有指针、生存期随 `wb`；`vec_final` 指针不跨 `vec_cells` 变更）、UB（ASan+UBSan 编排 74/74 含 70000 字体探针路径无异常；`u*_at` 全调用点边界）、所有权（无裸 new/delete）、容器失效（序列化期间 `ws.vec_cells`/`wb.vec_fonts` 只读）、并发（单线程）、异常安全（无 try/catch，bad_alloc 直传符合项目策略）、整数（`24*xf_count` 溢出需 2^59 字体不可达；字体名 cch u1 截断仅 `eFastWrite`，既定契约不报）、移动（`std::move(*res_font)` 检查后移动，正确）、浮点（无新路径）、字符串编码（宋体/charset 134 往返经 xlrd `font_list` 对拍；`encode_utf16` 代理对路径既有）、错误处理（`serialize_globals` 失败链完整传播、`[[nodiscard]]` 全覆盖）、模板/编译期、C++26 专项（无 execution/contracts/simd 使用）、性能（`font_rec_size` 与 `globals_size` 双调各重编码一次字体名，每次保存 O(名字节总数)×3，255 表量级可忽略，不报）均未发现问题。

增量逐项核验：空字体表默认路径与初版写出字节一致（`default_font` 逐字段比对旧硬编码：200/0/0/0x0190/0/0/0/1/0/5/0x01/Arial，全部 70 既有用例回归兜底）；globals 公式 `34+24·max(16,N)+Σ(20+2·码元)+Σ(12+2·码元)` 与 `serialize_globals` 逐记录算术核验一致（BOF 8 + WINDOW1 22 + EOF 4 = 34，XF 体 20 + 头 4 = 24，FONT 体 16+2n + 头 4 = 20+2n，BOUNDSHEET 12+2n），运行时不变量守卫兜底；XF↔字体映射（N≤16 时 ifnt=min(i,N-1) 收敛末位、N>16 时一一对应）与单元格 ixfe=字体索引（`u2_font < N` 校验门控）经 `write_font_roundtrip`（N=3）/`write_font_many`（N=20）往返断言；`eFastWrite` 越界索引收敛末位（`write_font_fast_clamp`：u2_font=5/N=3 落 Calibri）属既定契约；读侧 `FontInfo` 扩字段（`font_attrs` 用例：attr 0x003A/escapement 1/underline 2/family 3/charset 134）、`cell_font` 越级 nullptr、`eFastRead` 恒 nullptr 均有用例锁定；`sp.size() >= 14` 内层门在 `< 15` 外层门后恒真（死条件，零行为影响，纯风格不报）。

规范符合性复核（风格项，不入缺陷表）：维持既有基线立场（`OutBytes` 成员函数、`eFull/eFastWrite` 枚举值、局部变量前缀）；`import std;`、代码文件无注释、无 try/catch、命名转换、无函数指针、无裸 new/delete 均合规。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 74/74 全绿（70 单测 + unit_all + xlrd/synth/write 三对拍，含 `font_attrs`/`write_font_*` 六新用例），重编译零 warning；#18 以独立探针程序实证（修复应使 70000 字体报 `kInvalid`）。上轮（第九轮）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 0 MAJOR / 1 MINOR。**审查已收敛，可结束。**

### 第十轮修复（同日）

18 修复：

- **#18 [MINOR] 字体表无上限致 ifnt 回绕**：`writer/biff.cpp` 新增 `kst_font_count_max = 4096`，`write_workbook_bytes` 在表数上限后同位校验 `wb.vec_fonts.size() > kst_font_count_max` 报 `kInvalid`（"too many fonts"，两模式同生效——回绕面与模式无关，故不落 `eFastWrite` 跳过域）；上限 4096 同时对齐 BIFF XF 实际容量（单元格 `u2_font` ≤ 4095 → ixfe ≤ 4095）。用例并入 `write_font_validation`（3+4094=4097 字体拒绝）。校验清单同步补「字体数 >4096」。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 74/74 全绿，重编译零 warning；探针复验修复前触发输入——70000 字体 `eFull`/`eFastWrite` 均报 "too many fonts"，恰 4096 字体正常写出 222208 字节（ifnt 峰值 4095 无回绕）。审查已收敛，可结束。

## 第十一轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（20 文件，4681 行），对照 `../cpp26.md` 规范，重点为未提交的公式模块增量（新增 `src/formula/rpn.cpp` 1691 行 + rpn.hpp；`reader/biff.cpp` FORMULA/SHRFMLA(0x04BC)/ARRAY(0x0221) 解码集成与 `cell_font`；`writer/biff.cpp` FORMULA 记录序列化与字体/XF 扩展）。契约推断 + 14 维度扫描 + 边界穷举产出 **1 CRITICAL + 1 MAJOR + 1 MINOR**。

关键核验点（第三方源码取证）：FORMULA 记录 chn 4 字节 BIFF5-8 通用（POI `FormulaRecord`、oo 文档表），reader `cce@20/rgce@22` 无版本分叉正确；SHRFMLA col 1 字节（POI `CellRangeAddress8Bit` + `SharedFormulaRecord` field_2_reserved）、cce@8/rgce@10 正确；ARRAY col 1 字节、`_options(2)+notUsed(4)`（POI `ArrayRecord`）、cce@12/rgce@14 正确；共享/数组公式三路径（master 直填 + SHRFMLA map_shared + ptgExp/ptgTbl 延迟回填）语义正确；decode 侧无递归、全部 `need` 预检无越界；encode 侧递归下降/词法/优先级（`-2^2`=4、`2^3^4` 右结合、括号重建）与 Excel 一致；writer FORMULA 记录头 22 字节（grbit 0x0003 + chn 4 + cce）正确；globals 尺寸公式与 `serialize_globals` 算术一致（第十轮核验式不变量守卫仍生效）；ptgExp colFirst 键匹配经 LibreOffice `ReadSharedFormulaPosition` 无掩码读佐证与真实文件一致。

19. **[CRITICAL] 递归下降解析无深度上限，栈溢出崩溃（`formula/rpn.cpp` parse_cmp/parse_unary）**：`parse_cmp→concat→add→term→pow→unary→postfix→primary→(→parse_cmp` 每层括号 7 帧递归，无任何深度上限；rgce 长度检查在解析完成后（8204 上限）拦不住深嵌套短公式。触发：`encode_rpn` 收 `((((…1…))))` 约 300 层（约 600 字符合法形式文本，远小于 Excel 8192 字符公式上限）； unary 链 `----…1` 同理（每层 1 帧，约万级触发）。探针实证（修复前）：depth=250 正常返回，depth=300 进程崩溃（无输出）。修复：`Parser` 增 `st_depth` + RAII `DepthScope`（构造 ++/析构 --），`parse_cmp` 与 `parse_unary` 入口置守卫，超 `kst_depth_max = 128` 报 `kInvalid`（"formula nesting too deep"）；emit() 递归深度随之有界（AST 深度 ≤ 解析深度）。新用例 `formula_depth_limit`（200 层括号拒、300 连 ` -` 拒、50 层括号收）。
20. **[MAJOR] tMemArea/tMemNoMem/tMemErr 载荷跳 3 字节，实际 6 字节（`formula/rpn.cpp` mem token 分支）**：三 token（0x26/0x27/0x28 族）载荷为 6 字节（POI `MemAreaPtg` SIZE=7 = readInt(4)+readShort(2)，无内联 rgce；LibreOffice `ExcelToSc::Convert` 对该组 `Ignore(6)`，BIFF2 为 4），代码 `need(3); st_pos += 3;` 少跳 3 字节致流错位 → `b_ok=false` → 含此类 token（常量引用子表达式，INDEX/CHOOSE 范围表等）的合法公式整条文本丢失。附带问题：原实现压入空 `Node` 额外占一操作数，使紧跟的子表达式栈深多 1，末态 `vec_stack.size() != 1` 同样失败（LibreOffice 对 mem 族不压栈）。探针实证（修复前）：rgce=`[0x26 + 6×0 + ptgInt1 + ptgInt2 + ptgAdd]` 输出 `decode FAILED`（应得 `1+2`）。修复：跳 6 且不压栈（tMemFunc 0x29 跳 2 不压栈同步对齐）。新用例 `formula_mem_token`（mem_area/mem_func 两探针均断言 `1+2`）。
21. **[MINOR] 同坐标公式覆写后 SharedPend 残留回填（`reader/biff.cpp` FORMULA 分支）**：畸形文件同 (row,col) 两条 FORMULA——第 1 条 ptgExp 入 `vec_shared_pend`，第 2 条真公式直填 `opt_formula`——末尾回填只查 `e_id == kFormula` 不查覆写，map_shared 文本覆盖第 2 条真公式文本（与 #4/#7 同类覆写残留；被 NUMBER/LABEL 覆写的场景已被 e_id 检查拦截，仅 FORMULA-覆写-FORMULA 洞开）。修复：FORMULA 分支 `fn_reset` 后以 `std::erase_if` 清同坐标旧 pend，再按本条解码结果（shared 追加/非 shared 直填）重建。新用例 `formula_shared_overwrite`（slave ptgExp 后跟同坐标真公式 ptgInt7，断言文本 `7` 与缓存 7.0）。

其余维度结论：生命周期/悬垂（`peek()` 返回静态 `kTok_end`、span 不逃逸）、UB（`u*_next` 全 `need` 预检；崩溃面即 #19）、所有权、容器失效、并发（单线程）、异常安全（无 try/catch，bad_alloc 直传符合项目策略）、整数（cce≤65535、`10+cce`/`22+cce` 无溢出、行/列合成 int64 越界检查、ptgInt 0..65535）、移动、浮点（from_chars 溢出报错、NaN 仅产 "nan" 文本）、字符串编码（BIFF5 8-bit Latin-1、UTF-16 代理对/悬空半对/0xFFFF 函数名路径）、模板/编译期、C++26 专项（未用 execution/contracts/simd/占位符）、性能（`fn_def` 二分（函数表有序已核验）、`fn_def_name` 线性扫描仅解析期、预算低估仅 realloc）均未发现问题。边界穷举（空公式/单 token/截断 token/cch 0 与 255/区间倒序/`IV65536` 收/`IW1`/`A65537` 拒/七种错误字面量往返/双引号转义/深嵌套（#19））除上表外全部通过。

功能覆盖声明（非缺陷）：decode 对 ptgName/tRef3D/tArea3D/tNameX 返回 nullopt（`opt_formula` 留空，不误报）；encode 不支持 sheet 限定符、整列 `A:A`、空参数——失败/缺失对调用方可见。

规范符合性复核（风格项，不入缺陷表）：`RpnReader`/`Parser`/`OutBytes` 成员函数结构体、`kArr_funcs`/`e_kind` 等命名维持第三至十轮既有基线立场不阻塞；`import std;`、代码文件无注释、无 try/catch、无 C 风格转换、无函数指针、无裸 new/delete、`[[nodiscard]]`、to_chars/from_chars 选型均合规。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest **84/84 全绿**（80 单测 + unit_all + xlrd/synth/write 三对拍，含 `formula_depth_limit`/`formula_mem_token`/`formula_shared_overwrite` 三新用例），重编译零 warning；#19 修复后探针复验 5000 层括号与 50000 连 `-` 均正常报 "formula nesting too deep"（修复前 depth=300 即崩溃）。上轮（第十轮修复后）新增 0，本轮新增 1 CRITICAL + 1 MAJOR + 1 MINOR，未收敛。

### 第十一轮修复（同日）

19–21 全部修复（见上）：

- **#19 [CRITICAL] 解析深度无上限**：`formula/rpn.cpp` 新增 `kst_depth_max = 128` 与 `DepthScope`（RAII 增减），`parse_cmp`/`parse_unary` 入口检查，超限报 `kInvalid`（"formula nesting too deep"）。新用例 `formula_depth_limit`。
- **#20 [MAJOR] mem 族 token 载荷错位**：`formula/rpn.cpp` mem_area/mem_nomem/mem_err 分支改 `need(6); st_pos += 6;` 且移除空 `Node` 压栈；mem_func 维持跳 2、同步移除压栈（对齐 LibreOffice 无栈效语义）。新用例 `formula_mem_token`。
- **#21 [MINOR] SharedPend 覆写残留**：`reader/biff.cpp` FORMULA 分支 `fn_reset` 后 `std::erase_if` 清同坐标旧 pend。新用例 `formula_shared_overwrite`。

验证：三编排 ctest 84/84 全绿，重编译零 warning。上轮新增 1 CRITICAL + 1 MAJOR + 1 MINOR 已全部修复。**审查已收敛，可结束。**

## 第十二轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（20 文件，5665 行），对照 `../cpp26.md` 规范，重点为 c301c64 加密增量（`core/crypt.{hpp,cpp}` 新模块、`core/botan.{hpp,cpp}` Botan 薄封装、读侧三方案解密 FILEPASS{XOR/RC4/RC4 CryptoAPI}、写侧 RC4 加密与打开/保存密码 API 重载）。契约推断 + 14 维度扫描 + 边界穷举产出 **1 CRITICAL + 1 MINOR**。

22. **[CRITICAL] XOR 空密码下溢 `array::at` 抛异常致进程终止（`core/crypt.cpp` xor_key_method1）**：`karr_xor_initial.at(str16_pw.size() - 1)` 在空密码时 `size()-1` 回绕 SIZE_MAX，`std::array::at` 抛 `std::out_of_range`，项目无 try/catch，直接 terminate。触发：`decrypt_workbook_stream(stream, optional<u16string_view>{u""})` + 恶意构造 XOR FILEPASS（type=0，verify 字填 0xCE4B——空密码校验字 `xor_verify_word("")^0xCE4B` 恰为 0，攻击者完全可控）；探针实证（修复前）：`libc++abi: terminating due to uncaught exception of type std::out_of_range: array::at`。`open_workbook_*` 高层把空串密码折叠为「无密码」（错误路径安全），仅 `core::decrypt_workbook_stream` 导出接口直达——恶意 xls 附件 + 用户空密码尝试即崩溃面。依据：`std::array::at` 异常条款；[MS-OFFCRYPTO] 3.2.5 XOR 密码 1–15 字符（空非法）。修复：`decrypt_workbook_stream` XOR 分支长度检查改区间式（`kstr16_pw.empty() || size > 15` 报 `kWrongPassword` "FILEPASS: xor password length out of range"）。回归用例并入 `crypt_errors`（构造 XOR 流 + 空密码视图断言 `kWrongPassword`）。
23. **[MINOR] `encrypt_workbook_stream` 对 XOR 方案静默用 RC4 加密（`core/crypt.cpp`）**：函数无条件 `apply_rc4`，FILEPASS 为 eXor 时落入 capi 分支（`u4_key_bits` 默认 128），错误算法 + 错误密钥派生，静默产出损坏数据。库内唯一调用点（writer）自产 eRc4 FILEPASS 不可达，属导出接口防御缺口（计划反噪音规则 4）。修复：解析后、验证前加 `e_kind == eXor` 拒绝（`kUnsupportedEncryption` "FILEPASS: xor save not supported"，本库仅生成 RC4 FILEPASS）。回归用例并入 `crypt_errors`（XOR 流 + 任意密码断言 `kUnsupportedEncryption`）。

其余维度结论：生命周期/悬垂（`HashCtx`/`Rc4Ctx` RAII 配对、构造抛异常无泄漏、span 全即期）、UB（`u*_at`/`need` 全调用点预检复核）、所有权（botanc 裸指针仅经 RAII 包装存活）、容器失效、并发（单线程无共享）、异常安全（bad_alloc 直传符合项目策略，`create_or_throw` 对内建算法名不可达）、整数（`u4_key_bits/8`、cryptoapi `header_size+60` 64 位无回绕、`st_block*kst_block` 溢出需 2^54 字节流）、移动、浮点、字符串编码（SST CONTINUE 标志字节仅字符段重同步、`read_xl_string` 代理对边界、BOUNDSHEET lbPlyPos 明文豁免与 [MS-XLS] 5.3.1 明文记录集逐一核对）、错误处理（`[[nodiscard]]` 全覆盖）、模板/编译期、C++26 专项（无 execution/contracts/simd/占位符；botanc 为常规函数非函数指针，`import std;` 与 Botan 头经薄封装隔离合规）、性能（`collect_runs` O(n)、`fn_def` 二分、`rc4_keystream` 1024 分块）均未发现问题。边界穷举：空流/空密码（#22）/`u2_cch=65535`/fat 链环上限/DIFAT 109+127/0 字节流 mini/MULRK first==last/ptgRefN 14 位有符号越界拒/FORMULA 覆写（#21 态）/#19 深度上限态——除上表外全部通过。cryptoapi 验证区 `+60` 需求（实际 56 字节）为保守拒绝面，真实样本（`rc4cryptoapi_password.xls`）通过，不报。

规范符合性复核（风格项，不入缺陷表）：`HashCtx`/`Rc4Ctx`/`OutBytes` 成员函数结构体维持既有基线立场；`import std;`、代码文件无注释、无 try/catch、无 C 风格转换、无函数指针、无裸 new/delete（botanc 内部 `new`/`delete` 为封装层既定形态，对外 RAII 收敛）均合规。

### 第十二轮修复（同日）

22–23 全部修复（见上）：

- **#22 [CRITICAL] XOR 空密码崩溃**：`decrypt_workbook_stream` XOR 分支检查改 `kstr16_pw.empty() || kstr16_pw.size() > kst_xor_pw_units_max`，报 `kWrongPassword`。回归用例并入 `crypt_errors`（构造 BOF+FILEPASS(xor,verify=0xCE4B)+NUMBER+EOF 流，空密码视图断言拒绝且进程存活）。
- **#23 [MINOR] XOR 静默 RC4 加密**：`encrypt_workbook_stream` 在 `parse_file_pass` 后、`verify_password` 前对 `e_kind == eXor` 报 `kUnsupportedEncryption`。回归用例并入 `crypt_errors`（同流断言拒绝）。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest **88/88 全绿**（84 单测 + unit_all + xlrd/synth/write/encrypted 四对拍），重编译零 warning；#22 以独立探针程序复验——修复前同输入 `terminating due to uncaught exception`，修复后返回 `kWrongPassword / "FILEPASS: xor password length out of range"`，`encrypt_workbook_stream` 返回 `kUnsupportedEncryption / "FILEPASS: xor save not supported"`。上轮（第十一轮修复后）新增 0，本轮新增 1 CRITICAL + 1 MINOR 已全部修复。**审查已收敛，可结束。**

## 第十三轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（20 文件，5671 行），对照 `../cpp26.md` 规范。四模块（core / formula / reader / writer）并行独立审查 + 逐条人工复核（代码逐行核验、[MS-XLS]/[MS-OFFCRYPTO] 规格比对、msoffcrypto 参考实现比对、仓库 PCM 编译探针实证）。基线 #1–23 复核无回归。产出 **1 BLOCKER + 3 CRITICAL + 1 MAJOR + 4 MINOR**。

24. **[BLOCKER] XOR 偶数长度密码 pad 循环 size_t 回绕，栈越界读写（`core/crypt.cpp` xor_array_method1）**：`st_pad = 15 - len` 为奇数（偶数长度密码 2/4/…/14）时，每轮两次 `st_pad -= 1`，末轮 1→0→SIZE_MAX 回绕，`while (st_pad > 0)` 继续为真——`karr_xor_pad[SIZE_MAX]` 越界读、`arr_out[st_out]` 随 `st_out` 递减越过 0 后回绕向下越界写栈直至崩溃。规范伪码为带符号数学整数（−1 自然退出）。**真实 XOR 加密文件 + 偶数长度正确密码（如 "1234"、"password"）即触发**，非仅恶意构造。修复：末轮填 pad[1]/pad[0] 后 `if (st_pad == 0) break;`，与 msoffcrypto 带符号行为逐值一致；奇数密码路径不变。
25. **[CRITICAL] encode 侧 emit 沿 kBin 左链递归无界，栈溢出崩溃（`formula/rpn.cpp` emit）**：`parse_add` 等以 while 迭代建左链，绕过 `kst_depth_max=128`（#19 仅护住 parse 递归）；emit 沿 `vec_kids.front()` 每层 1 帧递归，深度=项数。且递归**下降段零输出**，输出预检（>8204）在展开段才生效，拦不住下降爆栈——探针实证：`"1+1+…"` 4096 项（8191 字符，入口长度门内）修复前 SEGFAULT；5001 项同崩，2001 项正常。`out.vec.size()>8204` 末检在 emit 全部完成后更防不住。修复双管：(a) `encode_rpn` 入口长度上限 8192（Excel 公式字符上限，不误杀合法输入）报 `kInvalid` "formula too long"；(b) **emit 改迭代式显式堆栈**（Frame{node,step} 三态机：0=左子/1=右子或参量/2=写 token），递归深度归零，8192 字符内任意输入不再触及栈深；AST 析构链随之有界（每层 ≤4 字节 rgce 下限约束深度 ≤2051，析构帧小无碍）。
26. **[CRITICAL] tRefN/tAreaN 无视 rowRel/colRel 标志，绝对引用错位（`formula/rpn.cpp` push_ref_rel/push_area_rel）**：两函数无条件把 row 字段当 16 位有符号偏移、col 低 14 位当有符号偏移叠加基点。按 [MS-XLS] RgceLocRel/ColRelNegU/RgceAreaRel：col 字 bit15=rowRel、bit14=colRel，标志为 0 时字段是**绝对坐标**（col 为无符号列号 MUST<256）而非偏移——`$C1`/`A$1` 类混合引用叠加基点后指向完全错误单元格，且输出永不带 `$`，绝对标记信息全丢。实证：字节 `2C 03 00 02 80` 基点 (10,10) 期望 `$C14` 实得 `M14`。修复：读 bit15/bit14，rowRel=0 行取字段绝对值、colRel=0 列取低 14 位绝对值（>0xFF 拒），按标志经 `ref_text` 补 `$`；词法器 `parse_ref_word` 与 `ref_text` 既有 `$` 支持，解码文本可安全往返。
27. **[CRITICAL] 延迟行 span-only 归并分支坐标丢失（`reader/biff.cpp` parse_worksheet 归并循环）**：合法文件 MERGEDCELLS 锚点格无值记录、锚点行已按序存入列号更大单元格时，span 条目经 `fn_pend_add` 入延迟行；归并时 `p_val==nullptr && p_main_same==nullptr` 分支下 `Cell cell_out;` 保持默认构造，仅回填 rowspan/colspan——输出格 `u2_row/u2_col` 恒 (0,0)，违反 Cell 公开契约「坐标=真实坐标」（`fn_pend_add` 已正确写入坐标而归并未取用，#15 机制引入的遗漏分支）。修复：补 `else if (p_span != nullptr) { cell_out = *p_span; }`。
28. **[MAJOR] tRefN/tAreaN 相对偏移越界未按规格回绕（`formula/rpn.cpp`，随 #26 一并修复）**：[MS-XLS] RgceLocRel 规定偏移结果 <0 或 >上限时按 0x10000（行）/0x100（列）调整至合法索引；实现整条 `b_ok=false` 拒绝，共享公式移动后产生的此类真实文件公式文本整体丢失。实证：基点 (0,0) 行偏移 −1 返回 nullopt，规格期望 `A65536`。修复：相对分支按模回绕（行 `((v%0x10000)+0x10000)%0x10000`、列同构 0x100）；绝对分支维持域检查不回绕。
29. **[MINOR] FORMULA 缓存 NaN 特定位型与 reader 特殊结果标记冲突（`writer/biff.cpp` FORMULA 分支对照 reader `u2_at(sp,12)==0xFFFF` 判型）**：writer 无条件按 IEEE754 落盘 `fp8_value`；高 16 位全 1 的 NaN（如 `bit_cast<double>(0xFFFF000000000001)`，字节 6=0x01 落布尔分支）回读被误判为字符串/布尔/错误特殊结果，写读往返类型翻转。修复：写前规范化 `std::isnan ? std::numeric_limits<double>::quiet_NaN() : 原值`（高字变 0x7FF8 避开标记，NaN payload 无语义）。
30. **[MINOR] `rc4_block_key` 导出接口对变长 salt 栈越界写（`core/crypt.cpp`，crypt.hpp 导出）**：契约「salt 恰 16 字节」仅实现内部成立（库内调用恒 `info.arr_salt`）；salt>16 时第 16 段 `std::copy` 写穿 336 字节栈缓冲（15·21+5+17=337>336）。同类 #23 导出接口防御缺口。修复：入口 `sp_salt.first(min(size,16))` 截断。
31. **[MINOR] `write_file_bytes` trunc 先行、失败路径原文件不可恢复（`core/fs.cpp`）**：`ios::trunc` 写前截断原文件，写入中磁盘满/IO 错误返回 kWrite 时原内容已丢、无回滚。修复：改临时文件（同目录 `原名.tmp`）写完关闭校验后 `filesystem::rename` 替换（失败时 remove 目标重试一次，兼顾 Windows 替换语义），任一步失败清理临时文件返回 kWrite，原文件全程不动。
32. **[MINOR] LABEL/RString 长串 CONTINUE 拼接未实现（`reader/biff.cpp` kLabel 分支）**：[MS-XLS] 2.5.3 允许记录内字符串跨 CONTINUE 续接，实现仅记录内取串，超长文本静默截断（SST 路径 StrSource 机制未复用；xlrd 同不续接、现实 BIFF8 基本只用 LABELSST）。修复：记录容量不足时构造 `StrSource`（BIFF8 `b_chars=true` 走 8/16 位切换标志字节续读、复用 `read_xl_string`；BIFF5 `b_chars=false` 无标志字节、逐字节 `ansi_push` 按码页解码），成功后回写 `cur.st_pos` 跳过已消费的 CONTINUE，失败保持既有「opt_str 空」语义。

驳回项（不立案）：XOR 密码须 ANSI 码页转换的主张——msoffcrypto 参考实现（本项目对拍基准）`xor_obfuscation.py` 直接以 Unicode 码点参与 verifier/key/pad 推导，与本库一致，非 ASCII XOR 密码两实现行为相同，无 1:1 冲突。

其余维度结论（四模块合计）：生命周期/悬垂（全 span 即期、无逃逸）、UB（`u*_at` 全部 81 处调用点边界逐点复核）、所有权（botanc RAII 形态复核无泄漏）、容器/迭代器、并发（单线程既定）、异常安全（无 throw、失败路径无半提交）、移动、浮点（除 #29 外 `f8_at` 位透传无运算）、字符串编码（除 #26/#32 外 SST/码页/代理对路径复核通过）、错误处理（[[nodiscard]] 全覆盖）、模板、C++26 专项（无 execution/contracts/reflection/simd/占位符）、性能（无显著项）除上表外均未发现问题。规范符合性（风格项不入表）：维持既有基线立场；`import std;`、无注释、无 try/catch、无 C 风格转换、无函数指针、无裸 new/delete 均合规。

### 第十三轮修复（同日）

24–32 全部修复：

- **#24 [BLOCKER] XOR pad 回绕**：pad 循环补 `if (st_pad == 0) break;`。新用例 `xor_even_password`（构造 XOR FILEPASS，verifier 按 `xor_verify_word(u"pw")^0xCE4B` 使偶数长度密码 "pw" 通过校验，断言 `decrypt_workbook_stream` 成功返回且进程存活；修复前该输入栈越界写崩溃）。
- **#25 [CRITICAL] emit 递归无界**：emit 改迭代式显式堆栈 + `encode_rpn` 入口 8192 字符上限。新用例 `formula_long_chain`（5000 项链入口拒绝、4096 项链 8191 字符 rgce 超限报 `kInvalid`、2000 项链 8003 字节正常编码）；修复前 4096 项链在本机 SEGFAULT 实证（首轮构建即复现）。
- **#26 [CRITICAL] rel 标志无视**：`push_ref_rel`/`push_area_rel` 重写，绝对分支取字段绝对值、相对分支按标志叠加并补 `$`。新用例 `formula_rel_flags`（`$C14`/`$C$4`/`M14`/回绕 `A65536`/区域 `$C11:O13` 五断言 + `$C14` 编码往返）。
- **#28 [MAJOR] 回绕缺失**：随 #26 同函数修复，模回绕语义。断言并入 `formula_rel_flags`（`A65536`）。
- **#27 [CRITICAL] span-only 坐标丢失**：归并分支补 `cell_out = *p_span`。新用例 `merge_span_coords`（行内 col5 NUMBER + 合并锚 (0,1) span 1×2，断言锚格 u2_row=0/u2_col=1/rowspan=1/colspan=2 且 col5 值不受扰）。
- **#29 [MINOR] NaN 往返翻转**：FORMULA 写前 NaN 规范化 quiet_NaN。新用例 `write_formula_nan`（`bit_cast<double>(0xFFFF000000000001)` 缓存值经写读往返断言仍为 kFormula 数值 NaN、非 bool/string）。
- **#30 [MINOR] salt 越界**：入口截断至 16。新用例 `rc4_salt_clamp`（17 字节 salt 与前 16 字节产出一致）。
- **#31 [MINOR] 非原子写**：临时文件 + rename 替换 + 失败清理。新用例 `fs_atomic_write`（首写、覆写、内容核验、无 `.tmp` 残留）。
- **#32 [MINOR] LABEL CONTINUE**：StrSource 复用（BIFF8 走 `read_xl_string` 8/16 位切换续读、BIFF5 逐字节 `ansi_push`）。新用例 `label_continue`（LABEL 记录内 3 单元 + CONTINUE 3 单元，断言 "ABCDEF"）。

验证：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **96/96 全绿**（91 单测 + unit_all + xlrd/synth/write/encrypted 四对拍），重编译零 warning；#25 崩溃面以修复前构建 SEGFAULT 实证锁死回归，#24 崩溃路径经代码逐轮推演 + ASan 编排全绿复验。上轮（第十二轮修复后）新增 0，本轮新增 1 BLOCKER + 3 CRITICAL + 1 MAJOR + 4 MINOR 已全部修复。**审查已收敛，可结束。**

## 第十四轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（20 文件 5781 行，第三方 botan 副本除外），对照 `../cpp26.md` 规范。四模块（core / formula / reader / writer）并行独立审查 + 逐条人工复核（候选发现逐行回读源码取证：字节偏移手推、[MS-XLS]/[MS-OFFCRYPTO]/[MS-CFB] 规格比对、xlrd/POI/msoffcrypto 参考实现比对、真实样本与 Win32 MoveFileExW 序列实证）。基线 #1–32 复核无回归；第十三轮修复（#24–#32）全部经独立复核确认无新引入缺陷（#27 归并四分支矩阵、#21/#32 FORMULA/LABEL 分支、#29 NaN 规范化、#25 迭代 emit 状态机、#26/#28 rel 标志与模回绕、#30 salt 截断、#31 原子写主路径——除下表 #33/#34 所指回退分支外均确认正确）。产出 **1 CRITICAL + 4 MAJOR + 5 MINOR**。

33. **[CRITICAL] `write_file_bytes` rename 失败回退路径无条件删除原文件（`core/fs.cpp:51-56`，#31 修复引入）**：rename 失败时先 `std::filesystem::remove(pth_file)` 再重试 rename。触发：Windows 下源 `.tmp` 被杀毒/索引/备份进程短暂持锁（rename 源被锁 → 第一次 rename 失败 → remove 原文件成功 → 第二次 rename 仍失败（锁未释放）→ 清理 tmp 也失败（被锁）→ 返回 kWrite 时**原文件已删、新内容困死在被锁的 .tmp 中**）；已在本机以 MoveFileExW 序列模拟实证最终态「目标文件不存在」。两实例并发保存同路径亦确定性触发（B 的 rename 因 tmp 已被 A 移走而 ENOENT 失败 → 经本路径删掉 A 刚发布的文件）。remove 与重试 rename 之间另有崩溃窗口（原文件与正式文件同时丢失）。本平台（LLVM/Win32）`filesystem::rename` 实测对已存在目标原生替换成功，该 remove-重试块整体无存在必要。违反 #31 自述契约「原文件全程不动」。修复：删除整个 remove-重试块，rename 失败仅清理 tmp 返回 kWrite。
34. **[MAJOR] 临时文件名固定为 `原名.tmp`，并发保存同路径互毁（`core/fs.cpp:31-32`）**：两进程（或线程）并发 `write_file_bytes` 同一目标时共享同一 tmp 路径，A/B 交错截断写入 → rename 发布的是交错混合内容，后 rename 者失败并可能经 #33 路径删除已发布文件。文件持久化库跨实例同路径保存属正常使用面。修复：唯一临时名（如 `原名.<pid>.<随机>`，同目录保 rename 原子性；随机源可复用 crypt 现有字节生成），或 `std::ios::noreplace` 打开 + 冲突换名重试。
35. **[MINOR] `decrypt_workbook_stream` 不幂等，二次调用静默损坏（`core/crypt.cpp:531-568`）**：FILEPASS 记录本身明文且解密后原样残留，对同一已解密缓冲再次调用时 `find_file_pass` 再次命中、`verify_password` 再次通过，XOR（ROR5 叠加）与 RC4（密钥流再异或）均非对合，静默损坏数据且返回成功。库内调用点（reader）仅调一次，属导出接口防御缺口（同类 #23/#30）。修复：解密成功后将 FILEPASS 记录区清零保长（msoffcrypto 同法），或在接口层固化单次调用契约。
36. **[MINOR] 代码文件含注释，违反 `../cpp26.md` 硬规则「代码文件一律不写注释」**：`core/crypt.cpp:25-26/49-50/190/254/359`、`core/botan.hpp:3-4`、`core/botan.cpp:15` 共 8 处（系 c301c64 加密模块引入，第十二/十三轮「无注释合规」结论对此二文件有误）。修复：删除（其中 :25 引用的 "[MS-OFFCRYPTO] 3.2.5" 章节号亦不准确，XOR 表/算法实为 2.3.7.2/2.3.7.3）。
37. **[MAJOR] tAttrChoose 载荷布局错建，合法 CHOOSE 公式解码失败或错乱（`formula/rpn.cpp:599-616`）**：[MS-XLS] 2.5.198.59 布局为 `ptg(1)+grbit(1)+data(2)+rgxtab(cxtab×2)`，data 即 cxtab；实现丢弃 data（line 604 `u2_next()` 弃值），再把 rgxtab[0]（首跳转偏移，如 `=CHOOSE(1,A1,B2)` 的 13）当条目数（line 609），再跳 `2+nc×2`（line 613）——共消费 `8+nc×2` 字节而非 `4+cxtab×2`。触发：任意含 tAttrChoose 的 rgce（Excel 保存 `=CHOOSE(...)` 即写）；典型结果 `need` 失败整条公式文本丢失（同 #20 语义），大公式中越过检查后 st_pos 落在 token 中部可静默产出错误文本。xlrd 佐证：`grbit,itab=unpack('<BH'); pos+=2*itab`。修复：捕获 data 字段为 cxtab，仅 `need(cxtab*2)` 后 `st_pos += cxtab*2`，删去 nc 读与额外 +2。
38. **[MAJOR] ptgSpace（0x18）完全未处理，含空格的合法公式解码失败（`formula/rpn.cpp:751-760`）**：[MS-XLS] 2.5.198.58，用户在公式中键入空格时 Excel 持久化 `[0x18][type:1][cch:1]`；0x18 不在常量表与任何分支，落入 `<0x20` 拒绝 → `=SUM( A1 )` 类极常见人工公式整条文本丢失（nullopt，opt_formula 留空）。修复：主循环 attr 分支旁增加 `if (ku1_ptg==0x18) { if(!need(2)) break; st_pos+=2; continue; }`（输出不重建空格，语义无损）。
39. **[MAJOR] ptgArray（0x20/0x40/0x60）未处理，数组常量公式解码失败（`formula/rpn.cpp` 第二 switch 无 id 0x00 分支；词法器拒 `{`）**：`={1,2;3,4}`、`VLOOKUP(x,y,{2,3})` 类公式 rgce 含 ptgArray（7 字节保留载荷，常量数据存于 rgce 之后的 ARRAY 表，`decode_rpn` 的 rgce span 拿不到）→ `b_ok=false` 整条文本丢失。两侧均失败干净无字节损坏。与 ptgName/tRef3D 既定覆盖声明同类，但数组常量比定义名更常见。修复二选一：扩展接口把 FORMULA 记录 rgce 后续数组表字节传入解码并渲染常量文本；或并入覆盖声明（在架构文件与 README 记录 ptgArray 同 ptgName 处理）。
40. **[MINOR] decode 产出文本超出 encode 子文法，往返不对称（`formula/rpn.cpp` 解码 658-668/678-680/715-716 vs 词法/解析 948/1518-1546）**：ptgIsect 产 `"A1 B2"`（词法器弃空格 → 编码报尾 token）、ptgRange 链产 `"A1:B2:C3"`（解析器仅支持单冒号对）、ptgMissArg 产空参数 `"IF(A1,,B2)"`（无空参数分支）——均失败干净不产错字节。修复（任选）：词法保留单词空格作 isect、kIdent 分支冒号链循环、空参数产 kMissArg 节点发 0x16；或文档声明编码子集。
41. **[MINOR] ptgNum 非有限值落文本 `"nan"`/`"inf"`（`formula/rpn.cpp:269-278/744-750`）**：`to_chars` 对 NaN/±Inf 成功返回（ec==0）并写 `nan`/`inf`，非 Excel 合法字面量，再编码报「identifier unknown」。Excel 从不写出此位型，仅畸形文件触发。修复：`num_text` 入口 `if (!std::isfinite(fp8_v)) return "0";` 或解码侧置 b_ok=false。

42. **[MINOR] eFull 写出对重叠/重复 MERGEDCELLS 区间不校验（`writer/biff.cpp:108-116/288-299`）**：校验仅倒序（r2<r1/c2<c1）与 c2>255；源文件含重叠或重复合并区间时（reader 仅滤倒序不滤重叠，#27 后坐标全保留），原样写出两条条目，Excel 判非法合并触发修复提示；自家 reader/xlrd 均不校验故对拍不可见（与 #10 表名查重同类防御缺口）。修复：eFull 校验块对 `vec_merges` 增去重与重叠检测（排序后线性扫），命中报 kInvalid（"merge ranges overlap/duplicate: " + 表名）。

驳回项（不立案）：reader 模块四文件（ole/biff）全量复审 0 新发现（fat 链内存放大、codepage 预扫污染、目录名奇数长度、`need_sectors` 回绕四个怀疑均被逐行证伪）；writer ROW 记录 grbit 布局初疑行隐藏错误，经真实产物 hex + xlrd 2.0.2 源码双重取证推翻（@12=0、@14=0x000F 全行可见，与真实文件一致）；XOR 密码码页转换主张第十三轮已驳回维持。

其余维度结论（四模块合计）：生命周期/悬垂、UB（81 处 `u*_at` 边界维持）、所有权、容器/迭代器、异常安全、移动、浮点（除 #41）、模板、C++26 专项（无 execution/contracts/reflection/simd/占位符）、性能均未发现问题；并发维度 #34（库内单线程立场其余成立）；错误处理 #33/#35。XOR 解密全路径（#24 后）对 len 1..15 奇偶逐值与 [MS-OFFCRYPTO] 2.3.7.2/2.3.7.3 伪码等价推演并经真实 Excel XOR 文件 420 格端到端实证；RC4 写侧密钥派生与 FILEPASS 布局与 [MS-OFFCRYPTO] 2.3.6.1/2.3.6.2 逐步核对一致；CFB 头/FAT/DIFAT 扩展/目录项/mini 阈值 4095|4096 边界/预算扩容路径逐项复核维持第九至十三轮结论。

规范符合性复核（风格项，不入缺陷表）：`import std;`、无 try/catch、无 C 风格转换、无函数指针、无裸 new/delete（botanc 封装层内除外，既定形态）合规；注释违规即 #36（升表因系硬规则且前两轮结论有误）。另记：`formula/rpn.cpp:265/741` 使用 `std::to_string`（cpp26.md 输出节要求 to_chars，第十一轮「to_chars 选型合规」结论对此二行有误），风格项不入表，可随手替换。

验证：本轮纯审查无代码改动，三编排 96/96 维持第十三轮修复后状态。上轮（第十三轮修复后）新增 0，本轮新增 0 BLOCKER + 1 CRITICAL + 4 MAJOR + 5 MINOR，未收敛；#33 为数据损毁面须优先修复，#37/#38/#39 为真实文件公式文本丢失面（同 #20/#21 严重性带）。

### 第十四轮修复（同日）

33–42 全部修复（见上）：

- **#33 [CRITICAL] rename 回退删原文件**：删除 `fs.cpp` 的 remove-目标-再重试块；rename 失败仅清理临时文件返回 `kWrite`，原文件全程不动。本平台（LLVM/Win32）`filesystem::rename` 实测原生替换已存在目标，回退块无存在必要。
- **#34 [MAJOR] 固定临时名**：`temp_suffix()` 以 `std::random_device` 两次 32 位抽取得十六进制后缀（与 crypt `random_bytes` 同源随机），临时名 `目标.<hex>.tmp`，同目录保证 rename 原子性。`fs_atomic_write` 强化为目录级扫描（前缀 `fs_atomic_case.` 且以 `.tmp` 结尾的残留即失败）。
- **#35 [MINOR] 解密不幂等**：解密成功后将 FILEPASS 记录中和——id 两字节与体清零、**保留 len 字段**。首版整记录（58 字节）清零破坏记录游走对齐（58%4=2，后续 WINDOW1 头错位被 `crypt_roundtrip` 回归当场拦下），保 len 后记录游走完整（探针复验：`pos 8 id 0x0000 len 54` → `pos 66 id 0x003d`），`find_file_pass` 不再命中、二次调用恒 no-op 成功。新用例 `crypt_idempotent`（XOR 流两次解密，第二次后字节与第一次快照逐字节一致）。
- **#36 [MINOR] 注释违规**：crypt.cpp 5 处、botan.hpp 2 行、botan.cpp 尾注共 8 处删除；src 树代码文件注释归零（实测 grep 复核）。
- **#37 [MAJOR] tAttrChoose 布局**：attr 分支捕获 data 字段为 cxtab，`need(cxtab*2)` 后 `st_pos += cxtab*2`，删去 rgxtab[0] 当条目数与额外 +2 的错读。新用例 `formula_attr_choose`（`=CHOOSE(1,A1,B2)` rgce 含 2 条跳表解码得全文本；截断 2 字节拒绝）。
- **#38 [MAJOR] ptgSpace**：新增 `ku1_ptg_space=0x18` 分支跳 2 字节（输出不重建空格，语义无损）。新用例 `formula_ptg_space`（`SUM(1)` 前导空格 token、`1+2` 操作数间空格 token 两断言）。
- **#39 [MAJOR] ptgArray**：`decode_rpn` 增第五参 `sp_array`（默认 `{}`，既有调用不动），reader 三调用点（FORMULA@22/SHRFMLA@10/ARRAY@14）传 rgce 后续尾段；rgce 内跳 7 字节保留 token，常量块按 POI `ArrayPtg`/`ConstantValueParser` 取证布局解码（`cols-1(1)+rows-1(2)+元素[grbit+载荷]`，五型：空/数值/字符串 8|16 位/布尔/错误），渲染 `{1,2;TRUE,#DIV/0!}` 型文本，字符串值带引号转义、未知 grbit 或非有限数值整条降级。新用例 `formula_array_const`（2×2 混合型、1×2 空+字符串、无尾段拒绝三断言）。编码侧 `{` 字面量维持子集（失败干净），边界登记入 ARCHITECTURE.md 遗留缺口。
- **#40 [MINOR] 编码子文法**：补空参数（调用实参循环遇 `,`/`)` 直接产 kMissArg 节点发 0x16，`IF(A1,,B2)`/`IF(A1,)`/`IF(,A1)` 往返字节稳定）与冒号区链（kIdent 分支循环，首对 ptgArea + 后续 ptgRange 二元链，`A1:B2:C3`/`SUM(A1:B2:C3,,5)` 往返字节稳定；解码侧 ptgRange 右操作数原子免括号使链文本无冗余括号）。交集运算符（空格 isect）维持编码子集（需词法器保留空格语义，风险收益比不划算，失败干净），登记 ARCHITECTURE.md。新用例 `formula_roundtrip_gaps`（5 条公式文本与字节双重稳定断言）。
- **#41 [MINOR] ptgNum 非有限**：ptgNum 分支 `std::isfinite` 门控，NaN/±Inf 整条降级（fail-closed，较报告原建议「落 "0"」更严——不发明值）。新用例 `formula_nonfinite`（NaN 拒、Inf 拒、1.5 正常）。
- **#42 [MINOR] merge 重叠/重复**：eFull 校验块增排序（r1,c1）+ 行窗扫描的重叠检测（重复区间为重叠子集，命中报 `kInvalid` "merge ranges overlap: 表名"）；另增合并数 4096 上限（`serialize_sheet` 顶部、两模式同生效，兼护重叠校验 O(n²) 面不被海量区间放大，与 #18 字体上限同构）。新用例 `write_merge_overlap`（重叠拒、重复拒、并列过、4097 条拒）。

测试基建：`karr_cases` 91→98（8 新用例 + `fs_atomic_write` 强化），`--list`/`--all` 同步；排障记录两条（探针实证）：`ByteBuilder::take()` 移动语义使 `rgce.vec` 复用变空向量致 `resize(SIZE_MAX)` 抛 `length_error`（测试侧改为 take 前拷贝）；#35 首版对齐缺陷如上。

验证：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **96/96 全绿 ×3**（单元 98 用例全过 + unit_all + xlrd/synth/write/encrypted 四对拍），重编译零 warning。上轮新增 0，本轮新增 1 CRITICAL + 4 MAJOR + 5 MINOR 已全部修复。**审查已收敛，可结束。**

## 第十五轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（24 文件 6013 行，第三方 botan 副本除外），对照 `../cpp26.md` 规范。四模块（core / formula / reader / writer）并行独立审查 + 逐条人工复核（[MS-XLS] 官方页原文取证、LibreOffice `excform.cxx` 源码取证、msoffcrypto 6.0.0 逐算法对拍、测试夹具逐字节复核）。基线 #1–42 复核无回归；第十三/十四轮修复态全部确认在位。产出 **1 CRITICAL + 1 MAJOR + 7 MINOR**。

43. **[CRITICAL] tAttrChoose 跳表少跳 2 字节，真实 CHOOSE 公式全部解码失败（`formula/rpn.cpp:747-752`，#37 修复不完整）**：[MS-XLS] PtgAttrChoose 明文：cOffset「specifies a value which is **1 less than** the number of elements in rgOffset」（rgOffset 含 cOffset+1 项：首项 + 每分支一项）；Rgce 文法 choose-expression 同构（first offset 与 (n+1)th offset 并存）。现码 `need(ku2_data*2); st_pos += ku2_data*2` 只跳 2×cOffset，少跳 2 字节——rgce 错位 → 后续 token 错读 → `b_ok=false` → 任意真实 Excel `=CHOOSE(...)` 公式整条文本丢失（同 #20/#37 严重性带）。LibreOffice `excform.cxx` AttrChoose 分支 `++nData; aIn.Ignore(nData * nFactor)`（跳 (cOffset+1)×2）交叉实证。#37 引据的 xlrd `pos += 2*itab` 系其 dump 调试工具的同型缺陷（xlrd 2.0.2 formula.py 已剥离 ptg 反编译，本不构成基准）。**回归用例 `formula_attr_choose` 向量本身按错误布局构造**（unit.cpp:3254 cOffset=2 只给 2 项 rgOffset，规格应 3 项）——修复须同步向量（`.u2(13).u2(23).u2(33)`）。最小修复：

   ```cpp
   if ((ku1_type & 0x04) != 0) {
     const std::size_t kst_jump{std::size_t{ku2_data} + 1};
     if (!need(kst_jump * 2)) {
       break;
     }
     st_pos += kst_jump * 2;
   }
   ```

44. **[MAJOR] BIFF5 引用类 token 一律按 BIFF8 布局解析，BIFF5 公式文本丢失/错乱（`formula/rpn.cpp:982-1052` tRef/tArea/tRefN/tAreaN 四分支）**：tRef `need(4)`/tArea `need(8)` 及 N 类同构，均为 BIFF8 布局（col u2 含 0x8000/0x4000 相对标志）；BIFF2-5 实为 **tRef 3 字节（rw u2 含行相对标志 0x8000/列相对标志 0x4000、行值掩码 0x3FFF + col u1）、tArea 6 字节（2×u2 行 + 2×u1 列）**。reader 三调用点（biff.cpp:990/1012/1029）透传 `wb.b_biff5` 且不按版本门控，biff5 仅 ptgStr 分支（rpn.cpp:453）生效——BIFF5（Excel 5/95）文件绝大多数公式（含单元格引用）错位 1-2 字节：通常 `need` 拒绝整条文本丢失，特定字节序下产出错误列号文本。附带差异：BIFF5 N 类相对引用字段语义（单元格上下文存绝对坐标、差值减基点；名称上下文 col 字节直接存相对偏移、行 14 位含 bit13 符号——LibreOffice `ExcRelToScRel` 两分支实证）。LibreOffice `excform.cxx` `case 0x24/0x25`（`ReaduInt16()+ReaduInt8()`、行掩码 0x3FFF）与 ooodocs 3.3.3 双源取证。修复：四分支按 `b_biff5` 分流尺寸与字段语义。
45. **[MINOR] 0x18 是 PtgElf*/PtgSxName 族，非「ptgSpace」，跳 2 字节错位（`formula/rpn.cpp:734-739` + 常量 :166，#38 前提证伪）**：[MS-XLS] Ptg 索引表明文：首字节 0x18 时第二字节 MUST ∈ {0x01,0x02,0x03,0x06,0x07,0x0A,0x0B,0x0D,0x0F,0x10,0x1D}（PtgElfLel/ElfRw/ElfCol/ElfRwV/ElfColV/ElfRadical/ElfRadicalS/ElfColS/ElfColSV/ElfRadicalLel/SxName），**不存在 PtgSpace token**；空格真身是 PtgAttrSpace/PtgAttrSpaceSemi（0x19 0x40/0x41，4 字节），通用 attr 路径 `need(3)` 恰好正确消费——空格公式的实际支持来自 attr 路径而非 #38 的 0x18 分支。0x18 族变长布局（ElfRw 7 字节等）被固定跳 2（连 ptg 共 3 字节）后续读错位；触发面：UsesELFs=1 的 Excel 97-2000 文件（自然语言引用/透视公式，规格注 178 明言 SHOULD NOT be used）。现处理比 fail-closed 更糟（可产错误文本而非干净失败）。修复：0x18 分支改 `b_ok=false`（并入覆盖声明），删 `ku1_ptg_space` 常量；夹具 `formula_ptg_space`（unit.cpp:3276/3284，第二字节 0x28/0x21 均非合法 Elf 子类，纯按臆造规格构造）改 0x19 0x40 真布局。
46. **[MINOR] push_call 对低优先级实参不加括号，union 实参文本歧义（`formula/rpn.cpp:708-716` 拼 713 + tList :807-814）**：tList（PtgUnion 0x10）节点 prec=0、文本含逗号，作函数实参时裸拼接——rgce `[tRef tArea tList tFuncVar]`（文法允许 union 直接作 val，无强制 PtgParen）解码得 `SUM(A1,B1:B2)`，再编码成功且变为 2 实参，静默语义改变。真实 Excel 产物因 union 语法必经用户括号（伴随 tParen、prec=atom）不受扰，仅 craft/畸形 rgce 触发。修复：push_call 实参 `prec < kInt4_prec_atom` 时加括号（与 kRange 右操作数同法）。
47. **[MINOR] tRef/tArea 绝对分支列域 >0xFF 不校验，产出非法列文本（`formula/rpn.cpp:491-493` push_ref / :583-591 push_area_abs）**：N 类绝对分支已校验并失败（:509-512 / :548-551），非 N 类 tRef/tArea 无域检查——craft 文件 col 字段 0x3FFF 产出越界列文本（不可再编码，但解码产出非法引用文本与 fail-closed 原则相悖）。修复：两处补 `(cl & 0x3FFF) > 0xFF → b_ok=false`。
48. **[MINOR] mem 族 token 不推进 rgcb 游标，mem+array 共存时常量错位（`formula/rpn.cpp:1002-1016` 只走 st_pos，st_extra 不动）**：RgbExtra 中 tMemArea 对应 PtgExtraMem（cce u2 + crgn u2 + crgn×8，LibreOffice `ReadExtensionMemArea` 实证），解码未消费——同公式 tMemArea 先于 ptgArray 出现时（rgcb 顺序 MUST 与 rgce 一致）`array_text` 从错误偏移读取，数组常量解码错误或假失败。修复：mem_area 分支按布局推进 st_extra，或登记「mem+array 共存不支持」。
49. **[MINOR] iftab=0xFFFF UDF 名调用解码文本不可再编码，未入覆盖声明（`formula/rpn.cpp:943-969`）**：decode 产 `MyFunc(a)` 文本，encode `fn_def_name` 仅认内置表必拒——与 #40 同类不对称，但不在既定覆盖声明清单（ptgName/3D/`{`/isect）。修复：声明清单补记，或 decode 对 0xFFFF 直接 nullopt 保持对称。
50. **[MINOR] mini FAT 未用项填 0 而非 FREESECT（`writer/cfb.cpp:138-147`，pad_to 零填实证 bytes.cpp:83-88）**：链项 [0, kst_mini) 写链后 `pad_to` 以 0x00 补齐扇区尾部，[kst_mini, kst_minifat×128) 恒为 0——违反 [MS-CFB] 2.3.2「未用 mini FAT 项 MUST 置 0xFFFFFFFF」（主 FAT 路径 :115 已正确预填 ku4Free，仅 mini 路径违规）。自有 reader/xlrd 只走链不游未用项故测试全绿（同 #8 csectMiniFat 自洽掩理），项目对写出面一贯取规范正确性立场。修复：mini OutBytes 先整扇区填 ku4Free 再写链，或链后对未用区间显式写 ku4Free。
51. **[撤销 2026-10-25]** **botan.cpp 标准库头 #include（`core/botan.cpp:5-6`）不立案**：初审按「第三方豁免仅覆盖 botan_all.h 不覆盖标准库头」升表；项目规范澄清（已补入 ../cpp26.md import std 条款）：**第三方库及其边界封装文件允许以 #include 引入标准库头**——botan.cpp 为 botanc C 边界垫层 TU，与 botan.hpp 的 stddef/stdint 同属边界形态，豁免适用。第十二轮「import std 合规」结论对此文件按澄清后的规范成立，非误。
52. **[MINOR] 三目取函数地址调用违反「严禁函数指针」（`core/crypt.cpp:73-77`）**：`(b_md5 ? botanc::md5_update : botanc::sha1_update)(p_ctx, …)` 三目两操作数退化为函数指针调用，违反 cpp26.md「函数指针处理：默认使用函数封装器，严禁使用函数指针」。修复：if/else 两分支直呼（或 botanc 增 `hash_update(bool, …)` 封装）。

驳回项（不立案）：⓪ botan.cpp std 头 #include（见 #51 撤销，规范澄清豁免）；① NUMBER 路径 NaN 位型原样落盘（writer/biff.cpp:300-305）——主张与 #29 同型，但 NUMBER 记录无 FORMULA 的 0xFFFF 特殊结果标记机制，自家 reader 与 xlrd 均按 IEEE754 位透传，「跨库误判/sNaN 不友好」无可复现错误输出实证，机制不成立；② lbPlyPos >4GB u4 截断——第四轮 #9 已明示接受残留（第六轮基线复核确认），不重复报；③ tFunc（0x21）解码文本再编码恒产 tFuncVar（0x42）——Excel 等价 token、文本稳定，观察项；④ core 模块 Rc4Ctx 循环内构造理论 OOM 半解密、`vec_mask` 2× 流峰值内存——项目禁 try/catch 形态下不可修/不显著，观察项。

其余维度结论（四模块合计）：生命周期/悬垂、UB（reader 71 处 `u*_at` 调用点边界式逐处核验、formula `need/need_extra` 全预检、`xor_key/array_method1` 界域证明）、所有权（botanc RAII 配对）、容器/迭代器（延迟行归并八组合矩阵复推通过）、并发（单线程既定；fs 随机后缀并发安全复验）、异常安全、移动、浮点（#29 NaN 规范化 FORMULA 路径两模式在位）、字符串编码（XOR/RC4 全算法与 msoffcrypto 6.0.0 逐算法一致含 pad 索引 `(i+count+tail*4)%16`、CryptoAPI 40 位密钥零填充、明文记录清单）、错误处理（fs 五分支全走查：失败仅清 tmp 不动原文件；FILEPASS 保 len 中和与记录游走经 msoffcrypto 同形态对拍）、模板、C++26 专项（无 execution/contracts/reflection/simd/占位符）、性能（#42 重叠校验排序+行窗算法含重复/包含/跨行交错全路径推演通过，4096 上限两模式封死 O(n²) 放大面）除上表外均未发现问题。第十四轮修复态验证：#33/#34（fs 原子写、random_device 走 Win32 rand_s 非退化形态）、#35（中和幂等）、#39（数组常量五型与 SerAr 结构逐字段吻合）、#40、#25/#26/#28、#32（LABEL CONTINUE 两路算术）、#42 全部确认在位；#37/#38 前提错误即 #43/#45。

规范符合性复核（风格项，不入表）：rpn.cpp:267/889 两处 `std::to_string` 残留（第十四轮已记，行号随增量漂移，建议随手换 to_chars）；`OutBytes`/`RpnReader`/`Parser` 成员函数、`eFull/eFastRead` 枚举值、局部变量前缀维持第三至十四轮既有基线立场不阻塞；其余（无注释、无 try/catch、无 C 风格转换、无裸 new/delete、[[nodiscard]]）合规——#52 为硬规则违例升表项；botan.cpp std 头豁免见 #51 撤销。

验证：本轮纯审查无代码改动，三编排 96/96 维持第十四轮修复后状态（ASan+UBSan 编排全绿复跑确认工作树）。上轮（第十四轮修复后）新增 0，本轮新增 1 CRITICAL + 1 MAJOR + 7 MINOR（#51 撤销后），**未收敛**；#43 为真实文件公式文本丢失面（同 #20/#37 带）须优先修复（连同夹具向量纠偏），#44 次之（BIFF5 支持面），#45 须同步纠正 #38 的错误规格引据记录。

### 第十五轮修复（同日）

43 修复（见上）：

- **#43 [CRITICAL] tAttrChoose 跳表项数**：`formula/rpn.cpp` attr 分支改 `kst_jump = (cOffset+1)·2`（rgce 内 token 总长 4+2·(cOffset+1)）。四源定谳：[MS-XLS] PtgAttrChoose「cOffset … 1 less than the number of elements in rgOffset」+ Rgce 文法 first/(n+1)th offset + LibreOffice `excform.cxx` `++nData; Ignore(nData·2)` + xlwt `ExcelFormulaParser` `struct.pack("<%dH" % (nc+1), *jump_pos)`（jump_pos 首项 `2·nc+2` 恰 token 尺寸−4；旧旁注原模型本即正确，第十四轮误订正，本批恢复）。**夹具 `formula_attr_choose` 向量纠偏**：cOffset=2 补足 3 项 rgOffset（`.u2(13).u2(23).u2(33)`）——原向量按错误布局构造、对旧码自洽假阳性；纠偏后旧码错位解析必拒、新码通过，双向锁死。截断 -2 拒绝断言不变（funcvar iftab 掉失即 `need` 拒）。已登记。

验证：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **96/96 全绿 ×3**（`formula_attr_choose` 纠偏向量在套内），重编译零 warning。#44–#50/#52 未修（非本轮范围），待后续批次。

## 第十六轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（24 文件 6013 行，第三方 botan 副本除外），对照 `../cpp26.md` 规范。全模块逐行人工审查 + 外部取证（LibreOffice `excform.cxx` `ReadExtensionArray` 原文取证、msoffcrypto/POI 布局比对、[MS-XLS] 5.3.1 明文记录集复核）。基线 #1–43 修复态确认在位；#44–#50/#52 未修维持（不重报）。产出 **0 BLOCKER + 0 CRITICAL + 0 MAJOR + 1 MINOR**。

53. **[MINOR] STRING（0x0207）长串 CONTINUE 拼接未实现（`reader/biff.cpp:1039-1072` kString 分支，#32 同类遗留）**：#32 修复只覆盖 LABEL/RString 分支，FORMULA 字符串结果的 STRING 记录仍只在记录内取串（`sp.size() >= 3 + kst_chars` 否则静默落空）。触发：FORMULA kind=0 字符串结果超记录容量（cch 大于记录剩余字节，串体跨 CONTINUE，[MS-XLS] 2.5.3 允许）——`opt_str` 保持 FORMULA 分支置的空串，`cell_text` 输出 `""`；xlrd 对同构输入输出记录内截断部分串，跨库输出分歧。现实频率低（字符串公式结果 >8220 字符），与 #32 同带。修复：照 #32 模式构造 `StrSource`（BIFF8 `b_chars=true` 经 `read_xl_string` 续读、BIFF5 逐字节 `ansi_push`），成功后回写 `cur.st_pos`；并同步审查 kString 的 BIFF5 路径（`2 + cch` 门槛外同样无续接）。

驳回项（不立案）：
- ⓪ **数组常量 SerAr 布局重疑（#43 型自洽夹具风险排查）**：对 `formula_array_const` 夹具按"夹具即按实现信念构造"风险重新取证——LibreOffice `excform.cxx` `ExcelToSc::ReadExtensionArray`（master 原文）逐字节比对：`nc(1)+1 / rw(2)+1`、EMPTY `grbit+Ignore(8)`、DOUBLE `grbit+8`、STRING `cch(2)+flags(1)+串体`、BOOL `byte+Ignore(7)`、ERROR `byte+Ignore(7)`——与 `rpn.cpp array_text` 五型消费量（8/8/3+体/8/8 载荷，即 grbit 后 8/8/…/8）完全一致，非自洽假阳性，维持第十五轮结论。
- ① **LABEL BIFF8 续接路径 `read_xl_string` 传掩码 flags（仅 bit0）**：rich/ext 位被掩致 runs/ext 未显式跳过，但 `cur.st_pos` 取 `src.st_next`（整记录粒度）隐式跳过尾部 runs/ext 字节，LABEL 串为记录链末数据，无后续串依赖 st_pos 定位——行为正确，非缺陷。
- ② **collect_runs 对 sheet 级 BOF 亦豁免**：[MS-XLS] 5.3.1 明文集即按记录 id 判定（全部 BOF），msoffcrypto 同形态（plaintext_headers 含 0x0809 无首记录限定）；第十三/十五轮真实加密文件 420 格端到端已实证，非缺陷。
- ③ **BIFF5 FORMULA 头 22 字节疑虑**：POI `FormulaRecord` options@14/chn@16/cce@20 对 BIFF5-8 同构（第十一轮取证维持），非缺陷。

其余维度结论：生命周期/悬垂（全 span 即期、emit 显式堆栈存 Ast 裸指针随 `res_ast` 生存期稳定、`vec_stack` 增长无失效面）、UB（`u*_at`/`need`/`need_extra` 全调用点边界复核、`xor_key/array_method1` 界域重推演 1..15 奇偶全覆盖、`st_pos+st_n` 无 size_t 溢出面）、所有权（botanc RAII 配对）、容器/迭代器（延迟行归并四分支 + span/val 继承矩阵复推、`map_pend` rehash 不涉 `vec_rows` 引用）、并发（单线程既定；fs 随机后缀维持 #34 修复态）、异常安全（无 throw、失败路径无半提交）、移动（`stream.vec` resize-后-memcpy 顺序正确）、浮点（#29 NaN 规范化两模式在位、ptgNum/array 常量 isfinite 门控在位）、字符串编码（SST 代理对跨界、BOUNDSHEET/FONT/FORMAT BIFF5/8 双路、`encode_utf16` 过长/代理拒绝路径复核）、错误处理（`[[nodiscard]]` 全覆盖、writer 校验链完整）、模板/编译期、C++26 专项（无 execution/contracts/reflection/simd/占位符）、性能（`st_est` 预算、`fn_def` 二分、`push_call` reserve）均未发现问题。

规范符合性复核（风格项，不入表）：src 树代码文件零注释、零 try/catch、零 C 风格转换、零裸 new/delete（botanc 边界垫层豁免维持 #51 口径）、`import std;` 合规均复验；`rpn.cpp:267/890` 两处 `std::to_string` 残留维持第十五轮随手替换建议；`OutBytes`/`RpnReader`/`Parser` 成员函数、`eFull/eFastWrite` 枚举值、局部变量前缀维持第三至十五轮既有基线立场不阻塞。

验证：本轮纯审查无代码改动，三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **96/96 全绿 ×3** 复跑确认工作树。上轮（第十五轮修复后）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 0 MAJOR / 1 MINOR。**本轮新增 BLOCKER / CRITICAL 数量为 0，审查已收敛，可结束。**

### 第十六轮修复（同日）

53 修复（见上）：

- **#53 [MINOR] STRING 记录 CONTINUE 拼接**：`reader/biff.cpp` kString 分支照 #32 模式补 StrSource 续接——BIFF8 路径（记录内 `3+2n`/`3+n` 容量不足时）构造 `StrSource{st_pos=3, b_unicode 按 flags, b_chars=true}` 经 `read_xl_string` 跨 CONTINUE 续读（每 CONTINUE 首字节重读 8/16 位标志）；BIFF5 路径（`2+cch` 不足时）逐字节 `src_get_u8` + `ansi_push` 按码页解码；两路成功后回写 `cur.st_pos = src.st_next` 跳过已消费 CONTINUE，失败（含 CONTINUE 缺失）维持既有「`opt_str` 空」语义不动 `cur.st_pos`。新用例 `string_continue`（BIFF8 跨 CONTINUE 得 "ABCDEF"、CONTINUE 缺失落空文本不误读、BIFF5 跨 CONTINUE 得 "ABCD" 三断言；`karr_cases` 98→99）。

验证：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **96/96 全绿 ×3**（单元 99 用例全过），重编译零 warning；旧码对第一断言输出 `[missing]` 必拒，修复后通过，回归锁死。上轮新增 1 MINOR 已修复。**审查已收敛，可结束。**

## 第十七轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 自有文件约 6k 行，第三方 botan 副本除外），对照 `../cpp26.md` 规范。四模块（core/reader/writer/formula）并行独立子审查 + 主审逐条源码核验 + 权威取证（LibreOffice `excform.cxx` ExcRelToScRel 原文、xlrd 2.0.2 `sheet.py`/`formula.py` adjust_cell_addr/rownamerel 原文、[MS-XLS] 2.4.164 Row / BoundSheet8 官方页亲取、[MS-CFB] 现行版+2015 存档版 PDF）。**基线勘误**：第十五轮 #44/#52 报告后修复批未落码（`git log -S` 实证 crypt.cpp 自 c301c64 后未动、rpn.cpp 引用分支无 biff5 路径），本轮重开补落。

54. **[重开#44 / CRITICAL] BIFF5 引用 token 按 BIFF8 布局解析（`formula/rpn.cpp` tRef/tArea/tRefN/tAreaN 四 case）**：`b_biff5` 仅 ptgStr 分支生效；tRef 无条件读 4 字节/tArea 8 字节，而 BIFF5 tRef 3 字节（行字 0x8000 rowRel/0x4000 colRel + 行 14 位掩码 0x3FFF + 列整字节）/tArea 6 字节，tRefN/tAreaN 同宽但相对分量为 14 位带符号行增量（bit13 符号）/8 位带符号列增量。错位致 BIFF5 全部含引用公式 `opt_formula` 落空（缓存值保留）。双源定谳：LibreOffice `excform.cxx:553/582`（`ReaduInt16()+ReaduInt8()` 3 字节、`ExcRelToScRel` 行字取标志非名字语境下 `SetAbsRow(nRow & 0x3FFF)` 实际坐标 + `SetRelRow(row - aEingPos.Row())` 相对互转）、xlrd `get_cell_addr` `unpack("<HB")` + `adjust_cell_addr_biff_le7`（`rowval>>15/14` 标志、`&0x3fff` 行、8 位列、`>=8192 → -16384` 符号扩展）。探针：正确 BIFF5 `D1+1`（`24 0000 03 1E 0100 03`）旧码 nullopt。
55. **[新 / CRITICAL] 共享公式成员相对平移缺失（`reader/biff.cpp` SHRFMLA 分支 + resolve 循环）**：SHRFMLA 仅按基址解码一次存模板文本，成员格（tExp 延迟回填）整串复制——下拉填充共享公式的全体非主格文本坐标错（主格 A1 `=B1*2`，成员 A5 显示 `B1*2`，Excel 应显 `B5*2`；缓存值全对）。语义双源：xlrd `rownamerel/colnamerel` 以 `(基+Δ)` 渲染（`%65536`/`%256`）、LibreOffice `SetRelRow(存储−基)` 存相对量按格解析，同构；数组公式（ARRAY）整域显示同一公式**不**平移。
56. **[新 / MAJOR] BIFF5 ptgStr 按 Latin-1 而非码页解码（`formula/rpn.cpp` push_str_token biff5 分支）**：`latin1_push` 固定，读侧其余路径均 `ansi_push`+`wb.u2_codepage`（如 biff.cpp STRING/LABEL）——cp1252 文件公式串字面量 0x80–0x9F 变 C1 控制符（`€`→U+0080）。
57. **[新 / MINOR] rgce 跨 CONTINUE 不拼接（`reader/biff.cpp` FORMULA/SHRFMLA/ARRAY 三处 cce 门限）**：`22+cce > 8224`（cce u16 规格可达，Excel 超限即写 CONTINUE）时门限按记录本地 span 拒绝，`opt_formula` 落空——#32/#53 同类遗留（第十六轮记录 #53 时已注明"FORMULA kind=0 字符串结果"带外仍未覆盖）。
58. **[新 / MINOR] 表名禁则不全（`writer/biff.cpp` kstr_name_bad）**：`:\/?*[]` 缺 U+0000/U+0003 禁含与首尾 `'` 禁则（[MS-XLS] BoundSheet8 stName MUST），eFull 校验模式产出违规 BOUNDSHEET（xlrd 宽容，往返正常）。
59. **[新 / MINOR] ROW reserved3 写 0 非 1（`writer/biff.cpp` ROW 体字节 13）**：[MS-XLS] 2.4.164 Row 布局亲核（字节 12 A–F 位域/13 reserved3「MUST be 1, and MUST be ignored」/14-15 ixfe_val 低 12 位 + G–J），writer `.u2(0)`@12-13 使字节 13 恒 0。零功能影响（读方 MUST 忽略），规格符合性问题。
60. **[新 / MINOR] lbPlyPos u32 静默回绕（`writer/biff.cpp` 表位置回填）**：工作簿流 >4GiB（16.7M 格 × 8KB 串理论可达）时 `static_cast<uint32_t>` 回绕仍"成功"落盘——第四轮 #9 曾记"接受"，但那是头部长度截断类；位置回绕产出指向错偏移的坏文件，属封回绕面既有惯例，应门。
61. **[悬置 UNCERTAIN] XOR 密码非 Latin-1 码元（`core/crypt.cpp` xor_key/xor_array）**：旧式 XOR 密钥/pad 派生按 UTF-16 码元（key 仅取低字节），疑应按 ANSI 字节——码元 >0xFF 时正确密码报 kWrongPassword。依 [MS-XLS] 2.5.168 密码表示法未定，现有 ASCII 交叉对拍样本无法证伪，待规格原文/非 ASCII 样本定谳。

驳回项（不立案）：
- ⓪ **#50 mini FAT FREESECT 销案**：现行版+2015 存档版 [MS-CFB] PDF 亲核——Mini FAT「Next Sector in Chain」值表仅含 ENDOFCHAIN，无普通 FAT 的 FREESECT 未用项要求；现码填 0 合规且尾部项不可达（链头全部在写入项内终结）。第十五轮 #50 系规格引文错误。
- ① **成员函数风格（RpnReader/Parser/DepthScope/OutBytes）**：cpp26「自由函数」与 RAII 封装既有张力，经十二至十六轮默许形态，纯风格低于门槛。
- ② **BIFF8 tRefN 列增量 14 位 vs xlrd 8 位截断**：本库 14 位符号扩展更精确（xlrd `&0xff` 低位截断有损），基线夹具锁定，不追改。
- ③ **BOF 4 字节体、BIFF5 头三疑点、SerAr、eFastWrite 截断面**：维持既定裁定。

其余维度结论（四模块合计）：生命周期/悬垂（全 span 即期、botanc RAII、cell_font 非拥有契约）、UB（`u*_at`/`need` 30+ 调用点门限复核、`xor_key/array_method1` 界域、AST 析构递归实测 512KB 栈存活）、所有权、容器/迭代器（erase_if 归并矩阵）、并发、异常安全、移动、浮点（NaN 规范化、非有限门控）、字符串编码（cp1252 表逐项对 WHATWG、encode_utf16 过长/代理拒绝）、错误处理（fs 原子写五分支、[[nodiscard]] 全检）、模板、C++26 专项、性能（CFB 输出经独立 Python 解析器端到端复析 mini/常规/DIFAT 三路）除上表外均未发现问题。

### 第十七轮修复（同日）

- **#44 [CRITICAL] BIFF5 引用 token**：`formula/rpn.cpp` 四 case 增 `b_biff5` 分支（tRef/tArea 实际坐标 + tRefN/tAreaN 增量，新增 `push_ref5/push_area5/push_refn5/push_arean5`，N-型行增量 bit13 符号扩展、列增量 int8）。
- **#55 [CRITICAL] 共享公式成员平移**：`map_shared` 值改 `SharedDef{str_template, vec_rgce, vec_tail, b_shift}`（rgce/尾段拷贝存）；新增 `decode_rpn_member(rgce, 成员行, 成员列, 基行, 基列, biff5, codepage, array)`——`decode_rpn_impl` 增平移量 `int4_drow/dcol = 成员−基`，BIFF8/BIFF5 普通 tRef/tArea 相对分量 `wrap(stored+Δ, 行 65536/列 256)`（`shift_row/shift_col`），N-型基址即渲染格自带平移；SHRFMLA `b_shift=true` 逐格重解码失败回退模板，ARRAY `b_shift=false` 共享文本。既有 `formula_read_shared` 跟随格错误预期（A1+1）按 Excel 语义翻正 A2+1。
- **#56 [MAJOR] BIFF5 ptgStr 码页**：`decode_rpn` 尾增 `u2_codepage=0` 默认参（既有调用不破坏），biff5 分支改 `ansi_push`。
- **#57 [MINOR] rgce 跨 CONTINUE**：`fn_splice_rgce`（StrSource 裸字节相位）FORMULA/SHRFMLA/ARRAY 三点接入，成功才推 `cur.st_pos`，尾段=末 CONTINUE 余量；rgcb 自身再跨 CONTINUE 仍降级（罕见面，登记遗留缺口）。
- **#52 重开 [MINOR] crypt 三目函数指针**：`HashCtx::update` 改 if/else 两分支直调（第十五轮报告未落码）。
- **#58 [MINOR] 表名禁则**：eFull 增 U+0000/U+0003 含入 + 首尾 `'` 拒绝（内部 `'` 不受限）。
- **#59 [MINOR] ROW reserved3**：体 12-13 字节 `.u2(0)` 改 `.u1(0).u1(1)`。
- **#60 [MINOR] lbPlyPos 门**：表循环内 `stream.vec.size() > kst_plypos_max`（0xFFFFFFFF）报 `kInvalid`。
- **#61 悬置**：未修，待 [MS-XLS] 2.5.168 原文定谳。
- 用例 6 新增（`karr_cases` 99→105）：`shrfmla_member_shift`（B1*2→B5*2 五行逐格，旧码恒模板必拒）/`biff5_ref_tokens`（tRef abs `$D$1+1`·rel `C2`、tRefN 增量 `B4`、tArea `$B$2:$C$3`，旧码按 BIFF8 宽度错位必拒）/`biff5_ptgstr_codepage`（cp1252 0x80→`"€"`）/`formula_continue_rgce`（cce 溢出 CONTINUE 恢复 `1+2`）/`sheet_name_bad_chars`/`row_reserved3_flag`（写出流模式扫描 0x0208 断字节 13=1，miyRw/ixfe 双字段防误配）。

验证：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **96/96 全绿 ×3**（单元 105 用例全过），重编译零 warning（逐文件强制重编核验）。上轮新增 0/0/0/1，本轮新增 1 CRITICAL + 1 MAJOR + 5 MINOR（另 #44/#52 重开补落、#61 悬置、#50 销案）。已登记。

## 第十八轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 自有文件 6417 行，第三方 botan 副本除外），对照 `../cpp26.md` 规范。全模块逐行人工审查，重点对第十七轮新增面（`fn_splice_rgce` 三接入点、`decode_rpn_member` 平移管线、BIFF5 四型引用分支、表名/ROW/lbPlyPos 三写侧收口）做回归向复核。基线 #1–60 修复态确认在位；#45–#49 维持未修（不重报）；#61 悬置维持。产出 **0 BLOCKER + 0 CRITICAL + 0 MAJOR + 0 MINOR**。

第十七轮新面逐项复核结论：

- **`fn_splice_rgce`（rpn.cpp #57）**：StrSource 裸字节相位（`b_chars=false`、空 CONTINUE 跳过、非 CONTINUE 记录即 `b_bad`）三点接入（FORMULA@22/SHRFMLA@10/ARRAY@14）游标推进核验——成功才回写 `cur.st_pos = st_next`，失败路径主循环以 kContinue 落 default 分支静默忽略残留 CONTINUE、不损后续记录（如迟到 STRING）对齐；`sp_tail` 取末段余量与 rgcb 再跨段降级面（罕见面）与既往登记一致。rgce 副本/尾段副本入 `SharedDef` 拷贝存，无跨记录悬垂。
- **共享公式成员平移（#55）**：`shift_row/shift_col` 仅对相对分量生效、绝对分量原值返回；N-型 token 以渲染格（成员格）为基自平移（`push_refn5/push_arean5` 用 `this->u2_row/u2_col`），与 BIFF8 坐标+Δ 模型、xlrd `rownamerel` 基+Δ 渲染同构；resolve 循环失败回退模板文本、`e_id==kFormula` 门防值覆写格误挂公式，全部在位。BIFF5 tRef 的「坐标语义」经 xlrd `adjust_cell_addr_biff_le7` 在公式格上下文 base=0 恒等变换再核（其平移仅作用于 NAME 语境），第十七轮模型无误。
- **BIFF5 引用四分支（#44）**：tRef 3B/tArea 6B 实际坐标（行字 0x8000/0x4000 标志 + 0x3FFF 行掩码 + 列整字节）、N-型 bit13 符号扩展/int8 列增量（`kint4_raw >= 0x2000 ? -0x4000 : 0`、`static_cast<int8_t>`）逐分支复核；`u2_cl_field << 2` 提升为 int 无溢出面，`static_cast<int16_t>(...) >> 2` 14 位符号扩展正确。
- **crypt XOR 界域终验**：`xor_array_method1` 对 `st_pad = 15 - n` 与 `st_out` 的回绕疑点按 n=1（奇）与 n=15（奇）及偶数路径全推演——n∈[1,15] 时 `arr_out` 下标恒在 [0,15]、`karr_xor_pad` 下标恒在 [0,14]，无越界；n=0/n>15 的越界路径调用侧不可达（`decrypt_workbook_stream` 对 eXor 先行 `empty || >15` 双门再 verify/apply，`apply_xor`/`xor_array_method1` 均为内部静态；公开 `verify_password` 的 eXor 分支只走 `xor_verify_word`，任意长度无界域面）。`xor_key_method1` 的 `karr_xor_initial.at(n-1)`/`karr_xor_matrix.at(0x68−7i)` 同受 n∈[1,15] 门保护（0x68−104=0 恰矩阵首项）。
- **写侧收口（#58/#59/#60）**：表名 U+0000/U+0003 含入 + 首尾撇号、ROW 体 `.u1(0).u1(1)`（字节 13 reserved3=1）、表循环 `stream.vec.size() > 0xFFFFFFFF` 先于 `vec_positions.push_back` 门，均在位；末表推流超 4GiB 时各 lbPlyPos 均在门内记录、CFB 侧 sector id 仍 u32 域内，无连带。

驳回项（不立案）：

- ⓪ **`encode_rpn` 上限 8204 与 FORMULA 记录体上限 8224−22=8202 的内部不一致**：rgce 长 8203/8204 的公式编码通过后必被 `serialize_sheet` 的 `kst_body > kst_rec_body_max` 拒绝——两端均干净失败（`kInvalid`），无坏文件产出，纯上限常数不咬合，观察项。
- ① **eFastWrite 契约面（LABEL u2 长度回绕/ROW col_last+1 回绕/表名·字体跳检）**：既定契约（非法输入不报错直接落盘、合法性由调用方保证），合法输入下输出与 eFull 字节一致由 `write_fast_parity` 锁定，不报。
- ② **collect_runs 尾部截断**：加密流记录游走越尾即停，余尾不解密——随后 `parse_globals` 同一记录游走必 `b_bad` 报 `kParse`，失败一致无半成品面。
- ③ **rpn.cpp:267/1051 两处 `std::to_string`**：规范建议 to_chars，第十五至十七轮已记随手替换建议，纯风格低于门槛，维持。

其余维度结论（全模块合计）：生命周期/悬垂（全 span 即期、`SpliceRgce`/`SharedDef` 拷贝存无悬垂、`Parser::peek` 静态哨兵 Tok 安全）、UB（`u*_at`/`need`/`need_extra` 全调用点门限复核、`u16 << 2` 整型提升无溢出、`emit` 显式栈 `Ast` 裸指针随 `res_ast` 生存期稳定、`stream.vec.resize(kst_globals)` 后 memcpy 定长核验）、所有权（botanc RAII 配对、`OleFile` 移动单拷贝）、容器/迭代器（延迟行归并 span/val 优先级矩阵、`map_pend` rehash 不涉 `vec_rows` 引用、`vec_final` 双路去重）、并发（单线程既定；fs 随机后缀维持）、异常安全（无 throw、失败路径无半提交、写侧 globals 不变量门在位）、移动（`stream.vec` 接管、`res_globals` 拷贝前尺寸校验）、浮点（NaN 规范化、ptgNum/数组常量 isfinite 门控）、字符串编码（SST 代理对跨界三态、`encode_utf16_to` 过长/代理/续字节全拒、BIFF5 ptgStr 码页路径）、错误处理（`[[nodiscard]]` 全覆盖、三编排全绿）、模板/编译期、C++26 专项（无 execution/contracts/reflection/simd/占位符使用面）、性能（`fn_def` 二分、`st_est` 预算、`push_call` reserve、writer 单缓冲）均未发现问题。

验证：工作树即第十七轮修复提交（ade7a39），三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest 实测 **96/96 全绿 ×3**。上轮新增 1 CRITICAL + 1 MAJOR + 5 MINOR 已全数修复（#44/#52 补落 + #55–#60），本轮新增 **0**。悬置清单：#45（0x18 ptgSpace 规格引据纠偏）/#46（push_call 低优先级实参括号）/#47（tRef/tArea 绝对列域 >0xFF 校验）/#48（mem 族 rgcb 游标）/#49（UDF 名覆盖声明）/#61（XOR 密码非 Latin-1 码元待规格定谳）——均 MINOR 级遗留，不阻塞收敛。**本轮新增 BLOCKER / CRITICAL 数量为 0，审查已收敛，可结束。**

## 第十九轮（2026-10-29）——ro 只读门面批（参考 python-calamine）

新增 `src/ro` 统一只读层（`cppxls::ro`）：`Reader::open_file/buffer/owned`（格式自动嗅探 zip→xlsx / OLE→xls，含 OLE 封装加密包与密码透传，嗅探失败报新增 `kBadFormat`）+ `sheet_names/sheets_metadata/sheet_by_name`（新错误码 `kSheetNotFound`）+ `read(idx, ReadOpts{b_skip_empty_area, opt_nrows, b_formulas})` 产出 `SheetGrid`（类型化 `CellValue` 稠密网格，锚定实际单元格推导的 used-range，不信文件 dimension）+ `iter_rows(idx)` 行级惰性迭代（仅 xlsx）。引擎 API（`open_workbook_*`/`parse_worksheet`/`seq_*`/写路径）零破坏。

**顺带修复的既有缺陷（实证三处）：**

- **#62 [MAJOR] xlsx 错误串→BIFF 码映射错位**（`xlsx/reader.cpp fn_err_code` 与 `xlsx/seq.cpp fn_fill_value` 同病）：`#NAME?`→0x24（应 0x1D）、`#NUM!`→0x2A（应 0x24）、`#N/A`→0x2B（应 0x2A），且漏 `#GETTING_DATA`（0x2B）——与 MS-XLS 2.5.6、openpyxl ERROR_CODES、本库自持 `rpn.cpp err_text` 三源不符。既有单测仅断言 0x07（两处一致）故未拦截。ro 层具名错误枚举（`CellErr`）落地即暴露，两处同步订正。
- **#63 [MAJOR] numFmt formatCode 属性从未被读取**（`fn_walk_styles` numFmt 分支误用 `fn_read_text` 读子树文本，OOXML 格式串在 `formatCode` 属性中，恒得空串）：既有测试无 numFmts 覆盖（grep 实证）。新增 `fn_walk_numfmt` 与公共 `load_styles_numfmt` 从属性正确读取。
- **#64 [MINOR] `ooxml_crypt.cpp fn_ecb_enc` 死代码**（性能修复批遗留，-Wunused-function 破坏零告警基线）：删除。

**引擎行为增强（有意变更）：** xls `eFastRead` 由「跳 FONT+FORMAT+XF」收窄为「仅跳 FONT」（FORMAT/XF 保留——ifmt 链为日期判定服务，记录体小、提速大头本就是 FONT）；xlsx `eFastRead` 由「整跳 styles.xml」改为「仅解析 numFmts+cellXfs」（跳 fonts/fills）；seq 管线 init 预载最小 numfmt + 捕获 `workbookPr@date1904`（`SeqStream` 增 `vec_formats/vec_xfs/b_1904`），`SeqCell` 增 `b_text` 标志（区分公式空串结果与缺失值）。`case_fast_open_parity` 断言按新契约翻正（fast 下 fonts 空、formats/xfs 在位）。

**ro 层设计要点：**

- `CellValue = variant<monostate, bool, int64, double, string, DateVal, TimeVal, DateTimeVal, DurationVal, CellErr>`；整值 double（|v|≤2^53）拆 int64，否则 double（对齐 python-calamine int/float 二分）。
- 日期判定样式驱动：`Cell::u2_xf → XfInfo::u2_format`（xls=ifmt / xlsx=numFmtId 统一）→ 自定义表（`vec_formats` 按 id 匹配优先，内含 duration `[h]`/`[mm]`/`[ss]` 括号段判定）或内置 id 表（14-22/27-36/45-47/50-58）；`is_date_format` 剥引文/转义/方括号段后扫描 d/D/y/Y/m/M/h/H/s/S。
- 序列数→日历：1900 系 serial≤60 假闰日区（60 = 不存在的 1900-02-29 → 降级回 double，对齐 python-calamine 越界降级语义），≥61 按 25569 纪元、≤59 按 25568 纪元；1904 系 0 = 1904-01-01；年份界 [1,9999] 外降级；分类规则 v<1→Time、整日→Date、混合→DateTime、时长格式→Duration（负值保号）；毫秒四舍五入进位跨日回写日期。
- used-range 取「首个非 kBlank 单元格至末行末列」；`b_skip_empty_area=false` 锚回 A1 补 monostate；`opt_nrows` 绝对行号封顶（0 → 空网格）。
- 网格规模门：`rows×cols > 2^24` 报 `kOutOfMemory`（远端单格面，xlsx 满幅 1M×16K 的理论 655GB 分配在 allocate 前拒绝；与引擎 `vec_rows` 连续化同类取舍已登记于 README 内存边界节）。
- `RowIter`（xlsx）：`seq_attach(shared_ptr<ZipFile>)` 零拷贝复用打开期的 zip（新公共入口，`fn_seq_init` 拆分为部件预载两段）；按表名直跳目标表（`st_sheet` 游标定位，不顺序解压前置大表）；行状态机产出「首行前空行（size-0 span）→各行（行宽=该行末格列+1，行内空洞补 monostate）」，`row_index()` 给绝对行号；seq 视图即时转存拥有串（SST string_view 生命周期约束在迭代器内消化）。
- 公式文本（`opt_formula`，去前导 `=`）经 `ReadOpts::b_formulas` 选装，同形网格——保留本库超出 calamine 的能力，默认零开销语义。

用例 14 项新增（`karr_cases` 142→156）：`ro_value_units`（纯函数锚点：45000=2023-03-15、59/60/61 假闰窗、1904、12:00:00、23:59:59.999 钳位、int/double/duration 拆分、格式启发式正反例、错误映射）/`ro_autodetect`（双格式同入口 + 垃圾字节 kBadFormat）/`ro_value_types`（六型 × 双格式，xls RK 位型 0x40040000）/`ro_dates_builtin`（内置 14 + General 对照 × 双格式）/`ro_dates_custom`（自定义日期/时长/数值 + 负时长 × 双格式）/`ro_dates_1904`（DATEMODE 与 date1904 × 双格式）/`ro_dates_time`（0.5/0/0.999999999 + 假闰日降级）/`ro_skip_empty`（默认裁剪/锚回 A1/nrows 封顶与 0/xls 侧）/`ro_by_name`（按名索引 + kSheetNotFound + 重复读缓存幂等）/`ro_merges`（双格式区间透出）/`ro_formulas`（公式网格选装）/`ro_err_named`（四错误枚举 × 读路径/迭代路径/xls——锁死 #62 修复）/`ro_iter_rows`（gap 行产出、行宽语义、双表定位、xls 拒绝 kInvalid）/`ro_fast_styles`（xlsx fast 最小样式新契约）。基准 `xls_bench_ro`（20000×8 含日期列 + 400×8 xls）：ro::read / raw engine / iter_rows 三路校验和互证。

验证：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest 全绿 ×3，重编译零 warning。已登记。

## 第二十轮（2026-10-29）——WebKit 内存安全法专项（cpp-memory-safety-webkit / C++Now 2025 Geoffrey Garen）

全量复审 `src/`（core 11 文件 / formula / ro / xls / xlsx，约 11.4k 行；third_party 仅审第一方调用面），方法换轴：不对照功能规格，专按 WebKit 四类缺陷（**Bounds 越界 / Type 类型混淆 / Lifetime 生命周期（引用计数+视图型） / UB**）逐调用点核查守卫算术，辅以 `-Wunsafe-buffer-usage` 旗级摸底与 vendored libxml2 的 ASan 微实验实证。产出 **2 CRITICAL + 3 MAJOR + 10 MINOR**；既有 19 轮功能审查覆盖面（守卫配对、SST/CONTINUE 拼接、FAT 环、RK 位移、共享公式平移等）在本方法下复核全部干净——缺陷集中在**视图生命周期**与**解密前置数据长度门**，恰是功能审查的盲区。

### 关键实证方法（本轮证据链——先说清楚为什么 ASan 三编排 96/96 全绿却漏掉了 CRITICAL）

对 `xlsx/seq.cpp fn_value_text` 的悬垂指控做了三级裁决：① vendored `xmlreader.c` 源码读证（1403-1412：Read 上移离开文本节点时对父节点 `last` 子节点 `xmlTextReaderFreeNode`，`DICT_FREE(cur->content)` 释放文本内容缓冲）；② 用 vendored libxml2 新鲜编译 ASan 微实验复刻「ConstValue 取视图 → Read 推进 → 使用视图」——**heap-use-after-free 实锤**（释放栈：xmlreader.c:1412 → FreeNode:474；分配栈：SAX2.c:1845 `xmlStrndup`）；③ 二分变体矩阵定位真实触发阈值：**`<v>` 文本 ≥ 2·sizeof(void\*)（x64 上 16 字节）才走堆分配**——`xmlreader.c:4728` reader 无条件附加 `XML_PARSE_COMPACT`，短文本内联进节点结构体（SAX2.c:1810-1815，覆盖 `properties`/`nsDef` 字段），节点进 `freeElems` 复用链而内容字节暂存——故**既有单测全部用 1~2 字符 `<v>` 值（"1"、"3"、"10"、"4"）恰好全落内联区**，ASan 无从报警。这不是守卫正确性胜利，是语料长度侥幸。

### 缺陷清单

- **#65 [CRITICAL][Lifetime-B] `xlsx/seq.cpp:466-475 fn_value_text` 返回悬垂视图（热路径 UAF 读）**：在文本节点上取 `xml_value`（= `xmlTextReaderConstValue` 纯借用 `node->content`），随后内层 `xml_next` 推进离开文本节点（对 ≥16 字节文本，该次 Read 在 xmlreader.c:1412 处释放 content 堆缓冲），再返回视图；`fn_fill_value`（seq.cpp:779）立刻 `from_chars`/串比较解引用 → 读已释放堆。**触发面即常规数据**：任何 ≥16 字符的数值格（17 位有效数字 double 如 `2.718281828459045`、`0.30000000000000004`）、长 `t="str"` 公式串结果——真实工程表格常态；敌意 xlsx 零密码直接触发。后果：ASan 崩溃 / 相邻堆字节被解析为格值（csv_dump 可观测 → 堆信息泄露）。ro 层 `iter_rows` 同路径受累（ro 的「即时拷贝」发生在 UAF 读之后）。**最小修复**：镜像 `fn_read_text` 的次序——先拷 `std::string` 再推进。回归锚点：seq 用例补 ≥16 字节 `<v>` 断言（现有一票用例均短文本，正是漏检根因）。
- **#66 [CRITICAL][Bounds] `core/ooxml_crypt.cpp:141-149 fn_cbc_dec_box` 非 16 倍数输入堆越界读（密码校验前可达）**：循环按 `kSt_block=16` 步进并构造定宽 16 字节 `sp_plain{vec_dec.data()+st_off, 16}`，`std::ranges::transform` 逐字节读——`vec_dec` 尺寸=输入尺寸，非 16 倍数时末轮越界读至多 15 字节。上游 `fn_parse_agile`（317-328）只验 `saltValue` 长度（==16）与三个 base64 字段**解码成功**，不验 `encryptedVerifierHashInput/encryptedKeyValue/encryptedVerifierHashValue` 长度；`fn_agile_decrypt`（468-469）在**任何哈希比对（即密码校验）之前**就把 `plan.vec_ver_in` 送入 `fn_cbc_dec`。敌意加密 xlsx（12 字符 base64 → 9 字节 verifier）+ 任意密码即达。只读越界（喂入哈希比较，泄露价值低）但属敌意输入直接堆 OOB。同型残留：`ooxml_agile_key`（约 658 行，现无调用方）。**最小修复**：`fn_cbc_dec_box` 入口 `% 16 != 0` 即 fail；`fn_parse_agile` 对三字段补长度门。
- **#67 [MAJOR][UB/契约] `core/botan.cpp:55-58 aes_new` throw 逃逸无抛出契约 API（两条敌意触发路径）**：库内零 try/catch（grep 实证）、全库错误码纪律，但 `aes_new` 对非 16/24/32 密钥长度 `throw std::invalid_argument`（另 `create_or_throw`）。路径 a：`fn_parse_agile` 独立校验 `hashAlgorithm` 与 `keyBits`（299-316）不交叉核对——`SHA1`（摘要 20B）+ `keyBits=256`（需 32B）→ `fn_key_bytes` 返 20B → 468 行 `fn_aes_new` 抛；路径 b：`encryptedKeyValue` 长度不受控（见 #66）→ `vec_secret` 可为 48B → 500 行抛。异常穿越 Result 帧直达应用（Test 亦无 catch → terminate）。**最小修复**：`aes_new` 返 nullptr + 调用方 fail；或 parse 阶段交叉核对 hash 摘要长 ≥ keyBits/8 与三字段长度门。
- **#68 [MAJOR][Lifetime-B] `xlsx/seq.hpp SeqCell::str_text/str_formula` 公共 API 返回复用缓冲视图**：`t="str"`/`is`/`f` 路径 `cell.str_text = stream.str_scratch`（seq.cpp:505-506/787-788/800-801）——指向 `SeqStream` 单一成员缓冲，下一次 `seq_cell_next` 的 `assign`（可能重分配）或 move 赋值（直接释放旧缓冲）即悬垂。库内唯一消费方 ro 已即时拷贝（ro/reader.cpp:104,118，实证），故当前无活缺陷；但 SeqCell 经公共头暴露、零生命周期标注——WebKit lifetimebound 纪律的正典违例。**最小修复**：头文件显式契约注释「视图仅存活至下一次 seq_cell_next」+ `[[clang::lifetimebound]]`；长期改返回拥有串。
- **#69 [MAJOR][Lifetime-B] `xlsx/seq.cpp:738→779 str_type` 属性视图跨推进使用（踩文档契约红线）**：`pick3` 在 `<c>` 上取 `t` 属性值视图（attr→children->content），随后 reader 多次推进深入 `<c>` 子树后 `fn_fill_value` 才解引用——违反 xmlTextReader「ConstValue 结果下次 Read 即释放」的文档契约；现存活仅因实现细节（`<c>` 元素节点及其属性在越过 `</c>` 回溯时才释放）。与 #65 同型一步之遥。**最小修复**：`pick.opt_b` 命中即拷 `std::string`。
- **#70 [MINOR][UB] `xlsx/reader.cpp:628,645 列宽换算浮点→整型越域 UB**：`width∈[255.998046875,256)` 时 `width*256.0+0.5 ≥ 65536.0`，截断值 65536 不可表示于 uint16 → [conv.fpint] UB（`<col width="255.999"/>` 触发）。实践良性，形式无界。修复：乘后 clamp 再转型。1004 行 `*20.0+0.5` 有界安全。
- **#71 [MINOR][Lifetime] `xlsx/reader.cpp:361-367 str_name` 跨 `fn_read_text` 推进后再比较**：同 #69 型；元素名经 dict 驻留（vendored reader 明注 names interned）故必活，纯契约卫生。
- **#72 [MINOR][Bounds·系统性] `core/bytes.cpp u1_at…f8_at` 无检下标基座**：NDEBUG 下 `span::operator[]` 无界，全库约百处调用点守卫经本轮与既往轮次逐一验证正确，但「守卫+读取」分离意味着未来任何一处漏配即静默 UB——WebKit 法以受检读基元+旗级强制消除该类。属加固项非活缺陷（详见旗级建议）。
- **#73 [MINOR][UB] `core/crypt.cpp:252 xor_key_method1` 空密码 `size()-1` 回绕**：`.at()` 受检但全库无 catch → 实际 terminate 而非报错。现不可达（crypt.cpp:551/592 前置拒绝空 XOR 密码，实证）。
- **#74 [MINOR][UB] `core/xmllib.cpp:177-183 reader_attr_pick3` 空 attr 名传 `xmlStrcmp(nullptr,…)`**：`fn_key` 对空名返 nullptr，兄弟函数（reader_attr_view 与 186 行 p_n3 分支）有判空而 p_n1/p_n2 无。现有调用方全为非空字面量（seq.cpp:695 "r"/"t"/"s"），潜伏。
- **#75 [MINOR][Bounds] `core/xmllib.cpp:50 reader_new` size_t→int 截断喂 C API**：`static_cast<int>(st_len)` 在 XML 部件 ≥2GiB 时错位（2^31→INT_MIN）。zip 路径有 512MiB 上限、OLE 路径需 ≥2GiB 实体文件，可达性低，降级登记。
- **#76 [MINOR][UB] `xls/ole.cpp:248-253` 敌意 u8_size 回绕使 reserve 估算塌缩**：`u8_size + st_sector - 1` 在 u64 域回绕 → 估算 0；后续插入受 FAT 链上限约束且 261 行长度校验失败收口——定义但错算，无内存后果。
- **#77 [MINOR][Bounds] `xls/writer.cpp eFastWrite` 长度门仅在 eFull 生效**：`b_validate` 关闭时 >4107 UTF-16 单元的 LABEL 串 u16 记录长/字数回绕（268-279）；font 名 u1 截断（93）、sheet 名长字节（414）同型。产出畸形文件（本库自读有界安全），写侧输入为调用方数据故非敌意面。
- **#78 [MINOR][Type·卫生] `xls/reader.cpp:710-712` lower_bound lambda 形参 u16 收窄 + `map_pend` u16 键**：上游 `ku4_maxcol` 门保证现值域安全，隐式收窄无编译期护栏。
- **#79 [MINOR][Bounds·API] `xlsx/reader.cpp:1530 parse_xlsx_worksheet` 不查 `st_idx < vec_xlsx_parts.size()`**：越界为 `operator[]` UB；索引来自 API 调用方非文件数据，ro 层姊妹入口有门。
- **#80 [MINOR][Bounds·DoS] 内存放大**：512MiB 部件门 + xml_open 二次拷贝 + seq 表切换瞬时旧游标并存 ≈1.5GiB 峰；SST 空 `<si/>` 头放大 ~6x（2.8GiB）。均限界无损坏。
- **#81 [MINOR][UB·契约] `ro/reader.hpp cell()` 用 `.at()`（抛出）破错误码纪律**；`read()/iter_rows() const` 经 `mutable vec_cache_` 无同步写——并发 const 读为数据竞争（UB），单线程语义下无虞，契约需文档或去 const。

### 旗级与工程化建议（WebKit 落地路线图第 1/2/4/5/6 步，本轮未动码）

1. **`-Wunsafe-buffer-usage -Wunsafe-buffer-usage-in-libc-call` 摸底已跑**：第一方 19 文件共 **68 条告警**（crypt.cpp KDF 的 std::array 迭代器算术 12 处、crypt/ooxml_crypt 两参 span 构造 9 处、`.data()+off` 算术若干）——本轮逐条核对**均无活缺陷**（尺寸常量局部可证），但旗不在 CI。建议按路线图：新文件即 error、旧文件入 skip list 单调递减（WebKit 9M+ 行一年 Bounds 采用率 94%、端到端性能成本实测 0%）。
2. **libc++ hardening 未开**：`_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE` 可使 span/vector 操作符全程带界——#72 受检读基座的编译期级解法；ASan 编排已有，但发布构建无兜底。
3. **View 型接口 `[[clang::lifetimebound]]` 全缺**（全库 0 处）：至少 `SeqCell::str_text/str_formula`、`xml_value/xml_local_name/xml_attr_view` 两族补标——#65/#68/#69 三案均可被 `-Wdangling` 家族前移拦截。
4. **快速失败断言缺位**（src/ 零断言）：逻辑不可达内部不变量（如 rpn `emit` 的 front()/back() 前置）建议 RELEASE_ASSERT 化——WebKit UB 封口法。断言≠错误处理：可预期失败仍走 Result。
5. 附带观察：`BuildAsan/`（大写）二进制陈旧（10-25，无 seq/ro 用例），实际 ASan 编排为 `build-asan/`——建议清理避免误跑旧覆盖。

### 验证

本轮纯审查+实证，未改动 src/。证据：vendored libxml2 ASan 微实验（三变体矩阵：len=1 内联不炸 / len=20 堆 UAF / 文档深度无关）与 xmlreader.c:4728、SAX2.c:1810/1845 源码引证；`build-asan/xls_unit` 现状全绿复跑（其绿恰为阈值侥幸的证据）；`fn_parse_agile`/`fn_agile_decrypt`/`aes_new` 调用链亲读定谳；`-Wunsafe-buffer-usage` 基线 68 条存档 `/tmp/unsafebuf_baseline.txt`。既有 19 轮基线（#1-64）不涉。悬置项 #45-49/#61 维持。

## 第二十一轮（2026-10-29）——WebKit 法审查修复批（#65–#81 全量落码）

第二十轮 17 项发现全数修复，14 文件 +361/−56。三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）ctest **155/155 全绿 ×3**，第一方全量强制重编零 warning，`xls_bench_xlsx`/`xls_bench_ro` 无回归信号（seq 68ms/160k 格维持，典型数值串走 libc++ SSO 无堆分配）。用例 `karr_cases` 156→162。

**CRITICAL 修复：**

- **#65 `fn_value_text` 先拷贝后推进**：返回型改 `optional<string>`，视图在 `xml_next` 离开文本节点前固化为拥有串（典型数值 ≤22 单元走 SSO，长串才堆分配）。**旧码必拒实证**：临时还原修复后 `build-asan` 下新用例 `seq_value_long`（18–20 字符 `<v>` 三型：长数值/长 `t="str"`/长小数）立即 `heap-use-after-free`（释放栈 xmlreader.c:1412，触点 `basic_string::__assign_external` 即 `fn_fill_value` 消费处），恢复修复后全绿——回归锚点与根因闭环。
- **#66 agile 长度门双层**：`fn_parse_agile` 对 `encryptedVerifierHashInput/encryptedVerifierHashValue/encryptedKeyValue` 补 `%16==0` 门（OOB 主修）；`fn_cbc_dec_box` 入口兜底同门（界内不变量局部化）；公共入口 `ooxml_agile_key` 对 `sp_enc_key_value` 补同门。

**MAJOR 修复：**

- **#67 aes 无抛出化**：`botanc::aes_new` 非 16/24/32 键长改返 nullptr（`create_or_throw` 同步换 `create`，`<stdexcept>` 移除）；`fn_parse_agile`/`ooxml_agile_key` 补 `fn_hash_size(e_hash) >= keyBits/8` 交叉核对（封 SHA1+256 类摘要短于键长的组合）；`fn_cbc_dec`/`fn_agile_decrypt`/`fn_standard_decrypt` 三处空盒守卫转 kParse 干净报错。新 `fn_hash_size` constexpr 助手。
- **#68 SeqCell 契约文档化**：`seq.hpp` 头注明确 str_text/str_formula 借用规则（`t="s"` 指向预载 SST 稳定；其余指向 scratch，下一次 `seq_cell_next` 失效，消费方须即时拷贝）。
- **#69 `str_type` 即时拷贝**：`pick.opt_b` 命中即 `assign` 为 `std::string`，消除跨 reader 推进的属性视图（其余 pick 字段 `opt_r/opt_s` 本就先于推进消费）。

**MINOR 修复（#70–#81）：** #70 列宽 `min(w*256+0.5, 65535.0)` 钳位（两处，UB 界 `[255.998046875,256)` 封死）；#71 `str_name` 在 `fn_read_text` 前固化为 `b_name_v/b_name_is` 布尔；#73 `xor_key_method1` 空密码兜底（`st_len` 钳 1，`.at()` 免回绕）；#74 `reader_attr_pick3` p_n1/p_n2 补判空（对齐 p_n3 分支）；#75 `reader_new` 补 `st_len > INT_MAX` 门（>2GiB 部件经 `xml_open` 转 kParse 而非长度错位喂 libxml2）；#76 ole 两处 reserve 估算改无回绕天花板除法（`u/s + (u%s!=0)`）；#78 `map_pend` 键与两处 lower_bound lambda 形参 u16→u32（消隐式收窄，绑定点更名 `u4_row_key`）；#79 `parse_xlsx_worksheet` 补 `st_idx` 界门转 kInvalid；#77 writer 三处结构性长度门（LABEL 4107+/font 255+/sheet 名 31）移出 `b_validate` 无条件化（对齐 formula 门先例；`font_rec`/`serialize_globals` 收窄签名）；#80 `seq_sheet_next` 先 `opt_cur.reset()` 再解压下一表（表切换峰值 3×part → 2×part）；#81 `ro/reader.hpp` 两处契约注释（`cell()` 前置条件与 at() 语义、`read()/iter_rows() const` 的惰性缓存并发语义）。

**工程化（路线图收口第一步）：** `CPPXLS_HARDENED` 预设补 `-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE`（pcm 与目标同步）——硬化编排下 span/vector 全程受检零断言触发，即 #72 受检读基座的编译期级落位；发布基线保持无检查（性能优先），硬化编排入 CI 兜底。

**新增回归用例 6 项**（156→162）：`seq_value_long`（≥16 字节三型 `<v>`，旧码 ASan 必拒）/`xlsx_agile_bad_fields`（9 字节 verifier 与 SHA1+256 两变体直击 `ooxml_decrypt`）/`xlsx_agile_long_secret`（`t_agile_ole` 参数化 48 字节 secret，密码校验通过后干净报错）/`xlsx_col_width_edge`（255.999→65535、8.5→2176）/`xlsx_worksheet_bad_idx`/`write_fast_long_label`（full/fast 双模式同拒）。

验证：三编排 155/155 ×3；第一方全量 touch 强制重编零 warning（error.cpp 文件名误匹配除外）；`seq_value_long` 旧码还原对照实测 UAF；`xls_bench_xlsx`（seq 68ms/160k、full 94ms、agile KDF 22ms）与 `xls_bench_ro`（ro::read 304ms/3轮、iter_rows 218ms）与第二十轮前量级一致。悬置项 #45-49/#61 维持不变。

## 第二十二轮（2026-12-06）——`-Wunsafe-buffer-usage` 进三编排并清零（issue #23）

issue #3 批准自研扫描器时留了一条前置约束：扫描器须过 memory-safety 全量审查。此前只做过一次探针，旗标不在任何编排里。本轮把旗标变成基线：自有代码的诊断全部改写清零，第三方头按系统包含隔离，审查记录留档，并勘误第二十轮与此前提错的两处数字。24 文件 +199/−158（CMakeLists.txt、库侧 15 文件、测试侧 8 文件），另新增 `Test/args.hpp`（29 行）。

### 旗标与第三方隔离

- **旗标进基线**：`CMakeLists.txt` 以 `check_cxx_compiler_flag` 探测后把 `-Wunsafe-buffer-usage` 加入公共告警旗标 `CPPXLS_WARN_FLAGS`。三编排各 25 个自有翻译单元（库 18、测试 7）全部带上，编译零告警。探测不通过时打配置告警并继续——CMake 声明支持 GCC 16+，而 GCC 16 的变更页没有这个旗标，写死会让该路线因无法识别的选项中断；编译器不支持时基线不生效，这一点在配置输出里明说。
- **第三方照旧静默**：`cppxls_botan`、`cppxls_zlib`、`cppxls_xml` 共 37 个翻译单元仍只用 `-w` 加公共旗标，不带告警旗标，输出不变（零）。
- **botan 头按系统包含隔离**：`cppxls_botan` 的包含目录由普通 `-I` 改为系统包含（`target_include_directories(... SYSTEM PUBLIC ...)`）。`botan_all.h` 的 30 条诊断出自系统头，不再报出；`botan_all.cpp` 自身的编译旗标一字未改。这 30 条没有用任何抑制去挡。

### 清零规模

在 HEAD f824c584 上以 `-fsyntax-only` 追加旗标实测：

| 范围 | 诊断行 | 去重位置 | 涉及翻译单元 |
|---|---|---|---|
| 库自有源文件 | 83 | 82 | 14 |
| `botan_all.h` | 30 | 28 | 1（经 `core/botan.cpp`） |
| 测试侧 | 37 | 30 | 7 |

与立项调查的 79 / 30 / 36 相比，库多 4 条、测试多 1 条，出自其后落地的几批（`core/text.cpp` 的码页分块路径 3 条、`xls/reader.cpp` 1 条、`Test/unit.cpp` 1 条）。库侧去重差的那 1 条是 `xlsx/writer.cpp:147` 的模板实例化重复报出；测试侧去重差 7 条，是 `Test/synth.hpp` 的 7 处在 `unit.cpp` 与 `bench_xlsx.cpp` 里各报一次。

按构造分类（去重位置，库 + 测试共 112 处）与统一改法：

1. **`from_chars` / `to_chars` 的区间端点**（库 32、测试 4）：`x.data() + x.size()` 与 `res.ptr` 跟它的比较，一律换成 `std::to_address(x.end())`——`string`、`string_view`、`std::array`、`span` 同一种写法。子区间的解析（公式词法的数字段）先取 `subspan`。`xlsx/writer.cpp` 的两处局部 C 数组（`fn_value_push`、`fn_col_push`）改 `std::array`：这版 Clang 对局部 C 数组的下标与算术同样报出，`std::array` 的 `operator[]` 不报。
2. **两参 `std::span` 构造**（库 19、测试 5）：整只容器就 `std::span{c}`；取前缀用 `.first(n)`；带偏移的切片用 `.subspan(off, n)`；`std::string` 转字节用 `std::as_bytes(std::span{...})`。
3. **指针与迭代器算术、`data() + 偏移` 切片、经裸指针下标**（库 28、测试 4）：`std::array` 的迭代器先取 span 再 `first` / `subspan`，配 `std::ranges::fill` / `std::ranges::copy`（这版 Clang 把 `std::array` 的 `begin() + n` 报出，`std::vector` 的不报，口径不一，一律不依赖迭代器算术）；`vec.data() + off` 的切片改容器的 span 再 `subspan`；经裸指针写入的循环下标改容器 `operator[]`。
4. **数组下标**（库 2、测试 2）：并入第 1、3 条处理。
5. **libc 调用**（库 1、测试 3）：`std::memcpy` 改 `std::ranges::copy`，其前长度相等的检查不变；两处 `std::atoi` 改 `std::from_chars`（`Test/args.hpp` 的 `fn_arg_int`，解析失败得 0）。
6. **`argv` 下标**（测试 12）：新增 `Test/args.hpp` 的 `fn_args`，把 `argv` 一次性物化成 `std::vector<std::string_view>`，七个测试程序的 `main` 一律读 `vec_args[k]`，下标与 `argc` 的对应关系不变。
7. **RC4 垫层**：`botanc::rc4_keystream` 的签名由裸指针加长度改为 `std::span<std::uint8_t>`，循环在 span 上 `first` / `subspan` 推进，不再做 `p_out += n`；每块先清零再让 Botan 原地异或 keystream 的做法不变，「从静态零数组拷贝」改为 `std::fill` 零。

每一处 `first` / `subspan` 的前置条件都按既有守卫核对过界内（包体长度先查不短于 8、块长是 16 的倍数、密码方案的密钥位数只取 40 与 128 等）；硬化编排下 libc++ 的受检模式会在这两族操作越界时断言，全集通过即是旁证。

### 抑制清单

库侧零抑制。测试侧一处：

- `Test/args.hpp` 的 `fn_args`，循环里的 `argv[i]`。`main` 的 `argv` 是 C 入口的裸指针，下标、指针算术、两参 span 三种取法都会被报，没有不带抑制的合规写法。集中在这一个函数里，`#pragma clang diagnostic` 以 `#if defined(__clang__)` 包住（GCC 下该告警不存在，包住可免未知 pragma 告警）。七个 `main` 因此不再各自抑制。

### 机器码对比与同态 A/B

**机器码**（基线编排，`llvm-objdump` 逐函数比较改前改后的目标文件）：`xlsx/seq.cpp` 的 48 个函数逐指令相同；`xlsx/reader.cpp` 只有 `fn_walk_sheet` 不同，指令数 3281→3271、调用数不变（225），差别在内联的整数 `from_chars` 溢出检查的指令选择上；`core/xml.cpp`、`core/text.cpp`、`core/fs.cpp`、`xls/ole.cpp`、`core/ooxml_crypt.cpp`、`xlsx/zip.cpp`、`xls/writer.cpp` 各函数指令数不变。另有几处小幅增长，都不在受测热路径上：`encode_rpn` +4（libc++ 的 `subspan` 对个数做 `min` 钳位）、`read_xl_string` +1（跳转表的一条短跳）、`apply_rc4` +6、`zip_pack` +4、botan 垫层 +8。

**同态 A/B**（`xls_bench_xlsx 5`，每项预热 1 轮取 5 轮最小值；改前改后两个程序在同一时段交错运行，各 4 次；下表为中位数，毫秒）：

| 轮次 | 语料项 | 改前 | 改后 | 改后/改前 |
|---|---|---|---|---|
| 实际旗标，改前先 | dense L full | 123.25 | 123.55 | +0.2% |
| | dense L seq | 76.00 | 76.10 | +0.1% |
| | sst L full | 269.10 | 273.20 | +1.5% |
| | sst L seq | 198.50 | 200.60 | +1.1% |
| | KDF（机器状态对照） | 21.75 | 22.05 | +1.4% |
| 实际旗标，改后先 | dense L full | 123.60 | 122.85 | −0.6% |
| | dense L seq | 75.75 | 75.80 | +0.1% |
| | sst L full | 269.45 | 273.70 | +1.6% |
| | sst L seq | 198.00 | 201.15 | +1.6% |
| | KDF | 21.75 | 22.20 | +2.1% |
| 对齐归一，改前先 | dense L full / seq | 123.35 / 74.95 | 122.50 / 74.70 | −0.7% / −0.3% |
| | sst L full / seq | 268.10 / 200.30 | 269.35 / 195.00 | +0.5% / −2.6% |
| | KDF | 22.25 | 22.15 | −0.4% |
| 对齐归一，改后先 | dense L full / seq | 122.10 / 74.80 | 122.55 / 74.25 | +0.4% / −0.7% |
| | sst L full / seq | 267.35 / 201.40 | 269.65 / 194.45 | +0.9% / −3.5% |
| | KDF | 22.65 | 22.65 | 0.0% |

判定：dense L 两轮都在 ±0.6% 内。sst L 在实际旗标下改后偏高 1.1–1.6%，但同一时段的 KDF 对照（代码逐指令相同的纯计算核）同样偏高 1.4–2.1%，顺序颠倒后依旧；sst 的 seq 路径（`seq.cpp`、`core/xml.cpp`、`xlsx/zip.cpp`）上各函数的指令数并不因本批改动而变（前两者逐指令相同），偏高的只能是链接布局移动带来的循环对齐效应。为坐实这一点另建了一对「对齐归一」的程序（两版都加 `-falign-functions=64 -falign-loops=64`，其余旗标相同）：KDF 回到持平（−0.4%、0.0%），sst L seq 反而快 2.6–3.5%，各形态差异正负翻转、落在 ±1%（sst seq 除外）。结论是没有本批改写引起的可见回归；sst L seq 的读数对链接布局敏感，单次 A/B 里 ±3% 以内的差异不足以判定回归或收益。

### 勘误

1. **「探针新 TU 零诊断」**（提交 3020a32 的说明）：在该提交本身上以旗标实测，扫描器本体 `core/xml.cpp` 有 1 条——`fn_fail_scan` 里 `to_chars` 的区间端点（该提交的第 227 行），不是零。该提交第一方合计 77 条。
2. **「68 条基线」**（第二十轮「旗级与工程化建议」第 1 条与「验证」一节）：按记录的旗标（`-Wunsafe-buffer-usage -Wunsafe-buffer-usage-in-libc-call`）在第二十轮当日提交 e961111 与次日提交 fab9d4e 上重测，均为第一方 12 个翻译单元 70 条、`botan_all.h` 30 条，合计 100 条，无重复行。68 与 70 相差的 2 条恰是 `core/botan.cpp` 垫层自身的两条（该提交的第 135、137 行，`rc4_keystream` 里的迭代器算术与 `p_out += n`）——推断当时滤掉第三方头诊断时把这两条一并滤掉了。存档 `/tmp/unsafebuf_baseline.txt` 已不存在，无从进一步核对。以本轮清零后的状态为准：基线是「零」，不再是一个条数。同条的构造分布（「crypt.cpp KDF 的 std::array 迭代器算术 12 处、crypt/ooxml_crypt 两参 span 构造 9 处」）与实测也不对应——crypt.cpp 16 条、ooxml_crypt.cpp 16 条、第一方两参 span 构造 18 条。

### 验证

三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）构建零告警，ctest 173/173 全绿 ×3（基线 11.57s / ASan 32.93s / 硬化 11.51s），无消毒器输出。

## 第二十三轮（2026-12-06）——两轴审查修复批

两轴审查（规范轴与票面轴）的发现按票逐张修复。本轮先记整批的概要，其后各票各记一小节。

### 两轴审查与修复概要

本轮是一次覆盖整个项目的两轴审查的全部发现一次修完：标准轴（规范轴）是 `cpp26.md` 的硬违规 18 类与坏味道 14 类，规格轴（票面轴）是 50 条（高 3、中 13、低 34）。审查范围是空树到 `4e241f3`，排除 `src/third_party` 与二进制夹具。发现拆成 34 张票（issue #12–#45）加一张补充票（issue #46），2026-12-05 到 2026-12-11 在分支 `fix/two-axis-review` 上逐票实施，一张票一个提交，总览在 issue #11。本节是整批的概要，其后各票各记一小节。

**各阶段**

- **域文档先行**。批次的第一个提交落档 ADR-0004 至 ADR-0008 与 GLOSSARY 的修订，代码票按这些决策实施。
- **阶段① 行为修复（issue #12–#22，补充票 issue #46）**。三条「高」：xls 写出没有行上限校验（越界行号被静默截断后返回成功）；`open_xlsx_file` 与 `open_xlsx_buffer` 不解密；深嵌套的 xlsx 部件让 `kParse` 守卫退化成栈溢出。其余是扫描器的 XML 1.0 符合性修正、放行面补拒与 libxml2 分歧清单定稿（ADR-0008）、xlsx 读取语义（列旗标、注音段）、BIFF5 码页（ADR-0007）、压缩段批量快路径与基准语料贴近真实、基准修正与重测、公式百分号链的深度守卫与表达式树改索引式、xlsx 写出的 ZIP 溢出门与 seq 错误码统一。补充票核实出票面登记的一个缺陷前提不成立（缺 DIMENSIONS 记录的工作表），按「以实际单元格为准」定案并用用例锁定。
- **阶段③ 约定小改（issue #23–#28）**。`-Wunsafe-buffer-usage` 进三编排并把自有诊断清零；截断模糊扫描成为常驻的 ctest 目标（issue #3 的两项前置约束就此落实）；研究工件与 libxml2 回滚路径下架；库代码、测试代码、脚本与构建三组约定小改。
- **阶段④ 结构手术（issue #29–#37）**。按依赖顺序做：读侧共享数据模型归 `core` 并以类型擦除的句柄持有格式附件、OLE 容器独立成模块、跨格式分流入口删除（ADR-0004）；全库迁到五个命名模块（ADR-0006）；成员函数改自由函数；按职责拆文件，跨实现单元的内部声明进接口单元的非导出段；类型化（枚举、句柄与分派归并）；xlsx 两条读路径共用内部层；去重、入口收敛与死代码清理；单元测试重组（12615 行的 `Test/unit.cpp` 拆成多个翻译单元，CTest 逐例清单改由脚本从注册表生成）。
- **阶段⑤ 存量风格（issue #38–#44）**。命名前缀表落档到 `ARCHITECTURE.md`（自定义类型的缩写表由脚本枚举）；五个模块与 `Test` 的存量变量名分五张票按表改名，合计 2456 处声明；类类型变量补花括号初始化；枚举值统一为 `kCamelCase`。
- **收尾（issue #45）**。文档最终一致性核对与基准重测；另查出写出路径的一处回退，记在该票小节里。

**证据方法**

- 行为修复先红后绿：新增用例在改前失败、改后通过；与 xlrd、openpyxl、msoffcrypto-tool 的交叉对拍是另一端的凭证。
- 行为不变的重构没有红灯可点，以改前改后的等价性比对代替。改前的可执行文件三编排都留存；行为对拍各 34 项（逐用例的输出、示例产物、加密产物的交叉解密、转储、模糊扫描），七条交叉对拍脚本配两套程序各跑一遍；函数级反汇编对比，规范化符号名之后逐指令相同，不同的逐个解释；改名票另有 token 端到端比对，改前与最终形态的差异只有计划内的标识符替换与花括号插入。
- 触及热路径或二进制布局的票加绑核基准：进程绑定在一个性能核上，改前、改后、改前的第二份副本三方交错，拉丁方轮换先后，24 轮以上。单峰格按中位数比，慢 5% 以上才算回退；多峰格的读数每次运行在两簇之间跳，只看最小值是否一致、更大语料的同路径格子是否持平。
- 每张票提交之前三编排清空重编零告警，ctest 全集通过。ctest 条目最终 198 项（188 条逐例，加 `unit_registry`、`unit_all`、`fuzz_xml_truncate` 与七条交叉对拍）。

**各票留下的待裁定项**（主代理都按「保守、行为不变」先做了，详见各 issue 的关闭评论）

- issue #33：九个热记录类型的分支体保持就地展开，`parse_worksheet` 没有拆到票面预期的规模；要不要为形态整齐接受性能代价。
- issue #36：xls 写出入口收成 6 个而不是每种来源一个（空密码改为不加密才收得成，那是行为变化）；读入口的第二个实参给 `{}` 会在 `OpenMode` 与 `std::string_view` 之间二义；`SeqStream::vec_part` 已无读写，保留只为不动二进制布局；公式模块的 `err_text` 与 xlsx 的错误码表有七项文本相同，要不要并成一张表；布局效应（`core` 的 XML 步进函数对地址对齐敏感）怎么处置。
- issue #37、#38、#39（提交已落盘，issue 未关闭）：`xls_unit --list` 的顺序改为按主题分组；ASan 编排下 `bench_corpus` 跑两次；两个首方 `.hpp` 与测试侧要不要整体迁模块；前缀表与规范示例的出入（整型前缀写作 `i4_`/`u4_` 而不是 `int4`/`uint4`、函数内 `constexpr` 局部不加 `k`、「不用 libc 缓冲函数」一条落在哪份文档、zlib `uLong` 的前缀）；模板形参类型的变量没有前缀规则；十处 `std::vector` 的圆括号带参构造保留。
- issue #40–#44：引用成员不能带默认成员初始化式；`fn_value_push` 的 `v` 与 `best_of` 的 `fn_tick` 是模板形参类型的变量，同样没有规则；七行超宽的字符串字面量未拆；测试语料档位的 `kS`/`kM`/`kL` 助记符只有一个字母。
- 另有一批没做的同构代码与登记备查项（单元格的种类借用 BIFF 记录号枚举、哈希表尾的静态断言挡不住漏加表行、xlsx 读侧把非 worksheet 部件一律标成图表等），都在对应票的「范围外发现与未尽事项」里。

### 按职责拆文件（issue #33）

超长的实现文件与函数按职责拆开，模块内跨实现单元共享的内部声明安置到接口单元的非导出段，测试侧的基准语料生成器从手工夹具合成器里独立成模块。改动面大而行为不变：拆分是文本级的搬动，搬进小函数与新文件的代码不做实质改动，以改前改后同一组可执行输出的逐字节比对代替红灯。34 文件 +6272/−5409。

#### 做法

- **分两步**。先在原文件内把超长函数拆成小函数，每拆一个就构建一次、比对一次输出；再用脚本按顶层块把实现单元分到新文件。脚本切分后核对行集合：拆分前源文件的每一行都要出现在某个新文件或接口单元的非导出段里，新增的行只有模块头部、命名空间括号与提升到接口单元的函数声明。四个模块的核对结果都是拆分前独有零行。
- **状态经参数传递**。拆分引入六个状态体承载原函数的局部状态——xls 工作表解析的 `SheetState`、全局子流的 `GlobalsState`，xlsx 工作表遍历的 `SheetWalk`、单元格读取的 `CellParts`，xls 写出的 `SheetDims`，CFB 打包的 `CfbLayout`。原函数里捕获上下文的七个 lambda 随之改成接收状态体或参数的自由函数：`fn_pend_add`、`fn_store`、`fn_find`、`fn_reset`、`fn_shared_key`，`fn_cell_xf`、`fn_dims_expand`。公式解码主循环里各分支的去向用一个枚举 `RunStep` 表示（已处理完、回到循环末尾的判定两种），没有引入新的全局量。
- **接口单元的非导出段**加在各 `export` 块之后，只放声明与类型定义，不放函数定义。五个接口单元的 `export` 块文本拆分前后逐字节一致（`core.cppm` 12577 字节、`ole.cppm` 1158、`formula.cppm` 1224、`xls.cppm` 5071、`xlsx.cppm` 5237，sha256 前后相同）。
- **为通过编译所必需的改动**三类。lambda 改自由函数时参数名换成合规名（`ku4_row` 成 `u4_row`、`kst_fonts` 成 `st_fonts` 一类）；`fn_parse_cmp` 的声明随提升进了接口单元，`parse.cpp` 里原先那条前向声明删去；`u1_at`、`u2_at`、`u4_at`、`f8_at` 四条 `using` 声明按各新文件的实际使用各留一份。搬动的行在差异里显示为新增，其中随搬动原样保留的存量写法（类类型局部变量不带花括号的声明 64 处等）没有顺手改。

#### 超长函数处置

清单十个全部拆分。九个拆后不到 150 行；`parse_worksheet` 由 694 行降到 211 行——冷路径全部拆出，九个热记录类型的分支体保持就地展开，原因见下面「热循环里的分支体就地展开」一节。

| 超长函数 | 拆分前 | 拆分后 | 拆出的小函数（行数） | 由 lambda 改成的自由函数（行数） |
|---|---|---|---|---|
| `parse_worksheet`（xls） | 694 | 211 | `fn_sheet_on_row` 6、`fn_sheet_touch_cell` 18、`fn_sheet_label_text` 57、`fn_sheet_formula_rpn` 36、`fn_sheet_on_formula` 38、`fn_sheet_on_sharedfmla` 37、`fn_sheet_on_array` 37、`fn_sheet_string_text` 58、`fn_sheet_on_defcolwidth` 6、`fn_sheet_on_colinfo` 8、`fn_sheet_on_mergedcells` 29、`fn_sheet_flush_pend` 61、`fn_sheet_fill_shared` 35 | `fn_pend_add` 9、`fn_store` 25、`fn_find` 28、`fn_reset` 8、`fn_shared_key` 4 |
| `fn_run`（formula 解码主循环） | 405 | 35 | 控制与分派：`fn_run_control` 39、`fn_run_operator` 78、`fn_run_ref` 68；从分支体拆出的压栈函数：`fn_push_isect` 10、`fn_push_list` 8、`fn_push_range` 12、`fn_push_uplus` 8、`fn_push_uminus` 8、`fn_push_percent` 7、`fn_push_paren` 7、`fn_push_err` 12、`fn_push_bool` 6、`fn_push_int` 13、`fn_push_num` 12、`fn_read_func` 12、`fn_read_funcvar` 41、`fn_read_ref` 17、`fn_read_area` 21、`fn_read_refn` 17、`fn_read_arean` 21 | 无 |
| `fn_walk_sheet`（xlsx 工作表遍历） | 293 | 47 | `fn_walk_rows` 33、`fn_walk_merges` 46、`fn_walk_cols` 50、`fn_walk_format_pr` 11、`fn_sheet_sorted` 49、`fn_sheet_apply_merges` 48、`fn_sheet_commit_rows` 15、`fn_sheet_fill_shared` 35 | 无 |
| `serialize_sheet`（xls 写出） | 265 | 44 | `fn_sheet_check_merges` 28、`fn_sheet_check_cells` 17、`fn_sheet_final_cells` 35、`fn_sheet_check_ranges` 30、`fn_emit_sheet_head` 14、`fn_emit_rows` 34、`fn_emit_cell` 61、`fn_emit_merges` 18、`fn_emit_sheet_tail` 15 | `fn_cell_xf` 9、`fn_dims_expand` 17 |
| `parse_globals`（xls 全局子流） | 221 | 64 | `fn_globals_check_bof` 13、`fn_globals_scan_codepage` 17、`fn_globals_on_bof` 7、`fn_globals_on_datemode` 6、`fn_globals_on_window1` 6、`fn_globals_on_boundsheet` 34、`fn_globals_on_sst` 33、`fn_globals_on_font` 41、`fn_globals_on_format` 34、`fn_globals_on_xf` 10 | 无 |
| `seq_cell_next`（xlsx 顺序流式） | 191 | 54 | `fn_seq_on_end_elem` 17、`fn_seq_on_row` 17、`fn_seq_cell_col` 46、`fn_seq_cell_children` 57、`fn_seq_read_cell` 45 | 无 |
| `xml_next`（core 扫描器步进） | 171 | 56 | `fn_scan_cdata` 28、`fn_scan_tag_name` 21、`fn_scan_end_tag` 20、`fn_scan_attrs` 46、`fn_scan_start_tag` 35 | 无 |
| `lex`（formula 词法） | 169 | 68 | `fn_lex_string` 25、`fn_lex_error` 19、`fn_lex_number` 35、`fn_lex_operator` 20、`fn_lex_word` 26 | 无 |
| `build_cfb`（ole 打包） | 163 | 38 | `fn_cfb_layout` 61、`fn_cfb_fat` 18、`fn_cfb_dir` 13、`fn_cfb_minifat` 14、`fn_cfb_head` 36、`fn_cfb_difat` 26 | 无 |
| `fn_parse_primary`（formula 语法） | 160 | 57 | `fn_parse_paren` 21、`fn_parse_call` 45、`fn_parse_range` 37、`fn_parse_ref` 14 | 无 |

- `parse_worksheet` 按记录类别与阶段拆：行记录、单元格记录的公共前处理、FORMULA、SHAREDFMLA、ARRAY 三类冷记录、合并区与列信息、收尾的挂起单元格归并与共享公式回填各成函数；LABEL 与 STRING 的取串、FORMULA 的 rgce 取段各自再拆一层。NUMBER、RK、MULRK、MULBLANK、BLANK、LABELSST、LABEL/RSTRING、BOOLERR、STRING 九类的分支体留在 switch 里就地展开，经 `fn_store` 与 `fn_reset` 写入。
- `fn_run` 按类别拆：控制 token（共享公式基址、空格、属性、字符串）一个函数，运算符与字面量一张分派表，引用与函数调用一张分派表；12 个二元运算符的分支留在分派表里。
- `fn_walk_sheet` 按 sheetData 行循环、mergeCells、cols、sheetFormatPr、排序去重、合并区回填、行提交、共享公式回填拆。`fn_read_c`（140 行，不在清单内）按单元格取值类型一并拆开：子元素读取、按 `t` 属性分派取值、公式与共享公式登记、样式索引。
- `xml_next` 按节点类型拆：新增 CDATA、名字、结束标签、属性、开始标签五个小函数；注释、XML 声明、处理指令、文本四类原本已有 `fn_scan_comment`、`fn_scan_decl`、`fn_scan_pi`、`fn_scan_text`，未动。
- 十个函数没有保留不拆的。拆出的函数之间仍有几处相同的代码段——FORMULA、SHAREDFMLA、ARRAY 三处的 rgce 拼接，LABEL 与 STRING 的取串，解码里字符串与内联函数名的读段——按去重留给后面的票的原则保持原样。

#### 实现文件的行数对照

| 实现单元 | 拆分前 | 拆函数后 | 拆文件后 |
|---|---|---|---|
| `src/formula/rpn.cpp` | 2233 | 2348 | `decode.cpp` 1201、`parse.cpp` 499、`lex.cpp` 209、`emit.cpp` 197、`func_table.cpp` 189 |
| `src/xlsx/reader.cpp` | 1624 | 1717 | `reader_workbook.cpp` 847、`reader_sheet.cpp` 730、`reader_xml.cpp` 158 |
| `src/xls/reader.cpp` | 1416 | 1579 | `reader_sheet.cpp` 877、`reader_globals.cpp` 460、`reader_stream.cpp` 216 |
| `src/core/xml.cpp` | 896 | 934 | `xml.cpp` 844、`xml_cursor.cpp` 100 |
| `src/xlsx/seq.cpp` | 880 | 928 | 844（不拆文件） |
| `src/xls/writer.cpp` | 670 | 746 | 746（不拆文件） |
| `src/ole/cfb.cpp` | 225 | 290 | 290（不拆文件） |
| `Test/synth.hpp` | 958 | — | `fixture.cpp` 610、`corpus.cpp` 292、`corpus.cppm` 63、`fixture.cppm` 77 |

接口单元只增不改：`formula.cppm` 36 → 153（非导出段 117 行）、`xls.cppm` 134 → 170（36 行）、`xlsx.cppm` 171 → 203（32 行）、`core.cppm` 425 → 432（7 行），`ole.cppm` 未动。`core/ooxml_crypt.cpp` 743、`core/crypt.cpp` 660、`xlsx/writer.cpp` 571 未动。拆分后库内 27 个实现单元合计 11655 行；不短于 150 行的函数只剩 `parse_worksheet` 一个（211 行，其中约 100 行是九个热记录类型就地展开的分支体），其余最长的函数是 `emit` 138、`load_ole` 129、`read_xl_string` 125、`write_bytes_impl` 121、`load_xlsx` 117、`fn_walk_styles` 111、`fn_array_text` 104。`seq.cpp` 从拆函数后的 928 行降到 844 行，是下面一节删去四个副本的结果。

#### 接口单元的非导出段

- `formula.cppm`（117 行）：类型 `FuncDef`、`RefField`、`Tok`、`Ast`、`Parser`；解码、语法、发射三方共用的 24 个 `ku1_ptg_*` 常量；函数 `fn_def`、`fn_def_name`、`err_text`、`lex`、`fn_parse_cmp`、`emit` 的声明。只被一个实现单元用的仍留在该单元的匿名命名空间里——解码专用的 20 个 `ku1_ptg_*`、8 个优先级常量、`Node` 与 `RpnReader` 在 `decode.cpp`，深度上限与 `DepthScope` 在 `parse.cpp`，`ref_word_flags` 在 `emit.cpp`。`err_text` 是解码与词法共用的错误码文本表，随函数表放在 `func_table.cpp`。
- `xls.cppm`（36 行）：类型 `RecView`、`RecCursor`、`StrSource`；记录头长度常量 `kStRecHeader`；函数 `rec_next`、`read_xl_string`、`src_get_u8`、`src_get_u2` 的声明。`rec_next` 的定义放在 `reader_sheet.cpp`——工作表解析是它每条记录都要走的调用方，同一实现单元内才能被内联；全局子流经接口单元的声明跨单元调用它。`fn_src_collect`、`fn_splice_rgce` 与 `SpliceRgce` 只被工作表子流用，留在 `reader_sheet.cpp` 的匿名命名空间里。
- `xlsx.cppm`（32 行）：类型 `XlsxState`；函数 `fn_fail`、`fn_skip_subtree`、`fn_read_text`、`fn_attr_u32`、`fn_attr_fp`、`fn_read_part`、`fn_root`、`fn_xlsx_state` 的声明。`fn_attr_flag` 只被样式解析用，留在 `reader_workbook.cpp`；`fn_attr_set` 只被列信息用，留在 `reader_sheet.cpp`；`fn_zip_part` 只被 `fn_read_part` 用，留在 `reader_xml.cpp`。
- `core.cppm`（7 行）：函数 `fn_local_of` 的声明，扫描器与游标查询两边都用；它依赖的 `fn_ns_bound` 留在 `xml_cursor.cpp` 的匿名命名空间里。
- `ole.cppm` 未加非导出段：`cfb.cpp` 没有拆文件，拆出的六个布局函数都只在这一个单元里用。
- `crypt.cpp` 与 `ooxml_crypt.cpp` 的两套删除器与句柄盒没有合并。两个文件本票未拆，各自的辅助函数只在本单元内使用，没有跨单元共享的需要；两套的分派方式也不同——`HashCtxFree` 按一个布尔在 MD5 与 SHA-1 之间分派，`HashFree` 按三值枚举在 SHA-1、SHA-256、SHA-512 之间分派，句柄盒一边只包一个 `unique_ptr`，另一边还带摘要种类与摘要长度。合并要改写两边的构造与分派，是行为面的实质改动。

#### 与 issue #35 的交界：seq.cpp 的四个副本

完整管线拆成 `reader_sheet.cpp` 与 `reader_workbook.cpp` 之后，两边共用的 `fn_fail`、`fn_root`、`fn_skip_subtree`、`fn_read_text` 提到了 `cppxls::xlsx` 的直接作用域。`seq.cpp` 的匿名命名空间里有同名同签名的四个副本，而函数调用的非限定名查找会把外层作用域的同名函数并入重载集，匿名命名空间里的同名函数遮不住外层，`seq.cpp` 里这四处的调用全部报二义。经裁定删掉 `seq.cpp` 的四个副本、改用共享声明，共 80 行；四个副本与完整管线的那份逐行逐字相同，`fn_read_text` 里的嵌套深度守卫与注音段跳过两边都有，行为不变。

这一项越出了本票的字面：它等于把「两条读路径共用内部层」（issue #35）里这四个函数的合并提前做了，是拆文件所必需的改动。其余重复一律未动——`fn_percent_decode` 两边实现本来就不同，`fn_norm_part`、`fn_zip_part`、`fn_walk_sst`、`fn_walk_rels` 等留给 issue #35。删副本后 `seq.cpp` 匿名命名空间里剩下的 22 个顶层块都仍有调用者，没有出现无调用者的辅助函数或常量。

#### 测试合成器的拆分

`Test/synth.hpp`（958 行）拆成两个测试模块，由静态库 `cppxls_test_support` 承载，头文件删除。

- `cppxls.test.fixture`（`Test/fixture.cppm` 77 行、`Test/fixture.cpp` 610 行）：手工夹具——`ByteBuilder` 与 `fn_bb_*`、BIFF 记录拼装、`OleSpec` 与 `make_ole`、`make_ole2`、`ZipSpec` 与 `make_zip`、`XlsxSpec` 与 `make_xlsx`。`deflate_raw` 用到的 `<zlib.h>` 放在实现单元的全局模块片段。
- `cppxls.test.corpus`（`Test/corpus.cppm` 63 行、`Test/corpus.cpp` 292 行）：基准语料生成器——形态、档位、参数、串与单元格的生成、`make_corpus_xlsx`、`make_corpus_xls`。它依赖夹具模块，夹具不依赖语料。

两个模块的接口单元只放导出声明与类型定义，实现放实现单元，都不再在头文件里放实现。用到的三个测试翻译单元改为 `import`：`unit.cpp` 两个都导入，`bench_xlsx.cpp` 与 `fuzz_xml_truncate.cpp` 只导入语料模块。其余五个测试翻译单元原本就不用合成器，未动；`args.hpp`、`xml_fixtures.hpp` 保持头文件形态。CMake 与 BMI 上没有障碍：测试支撑目标与库目标同一写法（`PUBLIC FILE_SET cxx_modules`，两个接口单元显式挂 std PCM 的依赖），一次配置通过。

#### 热循环里的分支体就地展开

实施时把 `parse_worksheet` 的十二类记录处理全部拆成了函数，`parse_worksheet` 降到 105 行。主代理复核时发现这样拆之后 xls 完整管线比拆分前慢：工作表解析阶段 dense L 档 +12% 到 +16%、rich L 档 +37%、sst L 档 +11% 到 +19%、sst M 档 +28% 到 +41%；xlsx 完整管线与顺序流式各项持平。这些数字是把基准进程绑定到一个性能核之后测的——这台机器是 i9-14900KF，有性能核与能效核，不绑核时同一程序同一项的读数相差可达 50%，各计时段落各自落在哪一档是随机的；实施时的粗略观察（各两次、未绑核）不足以得出结论。

定位用了十二组实验，都是临时改动，只留数据：

- 回退有两个各自独立的成因。其一，热记录类型的处理多了一层函数调用：`case kNumber: fn_sheet_on_number(sh, sp);` 让每条记录进入一次函数，而本平台 ABI 把按值的 `span` 放在栈上，进入它要先复制 16 字节，它内部每次调用 `u2_at` / `f8_at` 时又要再复制一次。热类型的处理函数仍是真实调用的七个版本都慢。其二，把这些函数强制内联之后出现的某种函数级整体效应——内联后比拆分前调用更少（拆分前每条 NUMBER 记录走 6 次真实调用，内联后只剩 4 次读取助手）、指令数相近，却每条记录仍慢约 45 个周期；再把循环内冷路径或循环后收尾的函数任一组内联它就消失。后一条的机理没有查清，两个不相交的改动各自都能消除它，说明它不是某段代码的结构问题。
- 排除掉的解释：拆文件本身（只把记录步进函数挪回同一单元，单独做无效）；循环对齐与函数对齐（`-falign-loops=64`、`-falign-functions=64`，都无效）；状态体里热标量的地址逃逸（把最大行列号与挂起字符串标志拿出状态体、按值传递，无效）；只降低 `fn_store` 的内联成本（拆成快慢两路，无效）。

修法：九个热记录类型（NUMBER、RK、MULRK、MULBLANK、BLANK、LABELSST、LABEL/RSTRING、BOOLERR、STRING）的分支体还原为 switch 里的就地展开，存储与重置仍经 `fn_store`、`fn_reset` 的真实调用——与拆分前同一形态，两个成因都不触发；`rec_next` 的定义移到工作表子流所在的实现单元，补回每条记录约 3 纳秒的一次跨单元调用。不引入编译器扩展属性：给全部内部函数加 `[[gnu::always_inline]]` 同样能恢复，因超出规范清单未采用。`parse_worksheet` 因此是 211 行而不是 105 行。改后与拆分前对比（绑定性能核，工作表解析阶段，取最小值与中位数）：六轮一组 dense L +5.7% 与 +0.5%、dense M 0% 与 −3.1%、rich L 0% 与 0%、sst L 0% 与 +0.9%、sst M −5.6% 与 −5.3%；十轮一组（复测三项）dense L −14.2% 与 −0.3%、rich L 0% 与 0%、sst L +3.7% 与 −4.6%。各格方向不一致，中位数都在 5% 以内。

留下的两条约定：其一，热循环里每条记录都要走的分支体保持就地展开，不为了缩短函数把它们包成函数调用——本平台 ABI 下每条记录多一层调用与几次 `span` 复制，实测慢约 9 纳秒（dense L 档每格 58 纳秒变 67 纳秒）；其二，测性能数字必须先把进程绑定到一个性能核，并多跑几轮同时看最小值与中位数。另有一项一直存在的低效登记备查：`u2_at` / `f8_at` 等读取助手是 `core` 模块的导出函数，对其它模块都是真实调用，且按值的 `span` 走栈，xls 工作表解析每条记录调用四次。

#### 等价性验证

改前先在三编排各构建一次并保存可执行文件。改后三编排各自比对，全部一致：

- `xls_unit --all` 的输出逐行相同，用例数 184 不变，`xls_unit --list` 相同。184 个用例里有 14 个直接调用顺序流式接口——`xlsx_seq_basic`、`xlsx_seq_types`、`xlsx_seq_multisheet`、`xlsx_seq_encrypted`、`xlsx_seq_bad`、`xlsx_seq_part_missing`、`seq_value_long`、`xlsx_write_eol_roundtrip`、`xlsx_write_xml_char`、`xlsx_read_semantics`、`xlsx_open_pw_utf8`、`crypt_read_pw_utf8`、`xml_scan_conformance`、`bench_corpus`——覆盖了上面删副本的那条路径。
- `xls_write_demo` 的三份明文产物（完整、迷你、快速）与 `xls_xlsx_write_demo` 的产物逐字节相同；带随机盐的加密产物比对解密后的转储，相同。
- `xls_csv_dump` 对 `Test/files` 下六个明文夹具（默认与 `--fast` 各一次）与两个加密夹具的转储逐字节相同。
- `xls_bench_xlsx`、`xls_bench`、`xls_bench_save` 退出码都是 0；`xls_bench_xlsx` 各语料的部件大小与格数核对行相同，`xls_bench_save` 的产物字节数相同，耗时数字不计。
- `xls_fuzz_xml_truncate` 的输入数与切点数相同（769 个输入、88378 个切点），退出码 0。

构建与测试：三编排（基线 Build / ASan+UBSan build-asan / 硬化 build-hard）按原选项重新配置后各做一次 clean-first 全量构建（129 步），配置与构建零告警，ctest 176/176 全绿 ×3（基线 13.34s / ASan 67.29s / 硬化 13.74s），无消毒器输出。分支体还原之后重做了一遍等价性比对（拆分前与最终版，基线编排）：`xls_unit --all` 的输出逐行相同、`--list` 的 184 个名字相同；四个明文示例产物逐字节相同；`xls_csv_dump` 对八个夹具的 16 份转储与五个演示产物的转储（加密产物带密码）逐字节相同；`xls_bench_save`、`xls_fuzz_xml_trunc` 的输出除计时数字外相同。

### 类型化（issue #34）

裸数字与裸句柄换成类型，行为不变，以改前改后同一组可执行输出的逐字节比对代替红灯。三件事：公式 token 的 43 个裸字节常量改成两个 `enum class`；数据模型上的种类与位标志改成九个 `enum class`，成员前缀由 `u1_`、`u2_` 换成 `e_`；摘要句柄从 `void*` 改成不完整类型加 `unique_ptr`，哈希算法的分派从散在两个文件里的九处分派归并到垫层的一张表。32 文件：库侧 24 个源文件、测试与示例 5 个、文档 3 个（ADR-0005、README 与本文件）。接口单元的 `export` 块随之变化——这是票面预期的改动，测试、示例程序与 README 里的相关写法同步。

#### 公式 token：两个值空间，两个枚举

- 43 个常量不是同一个值空间。ptg 字节的低 5 位是 ptg 类别码，bit 5–6 是类型字段（[MS-XLS] 的 `PtgDataType`：REFERENCE 0x1、VALUE 0x2、ARRAY 0x3），bit 7 保留。`formula.cppm` 的 24 个与 `decode.cpp` 的 `exp`、`tbl`、`isect`、`space`、`attr` 是完整的 ptg 字节；`decode.cpp` 另外 14 个是类别码，只在 `fn_run_ref(rd, ptg & 0x1F)` 的 switch 里用。两者有 13 对同值异名（`ku1_ptg_func == ku1_ptg_exp == 0x01`、`ku1_ptg_name == ku1_ptg_add == 0x03` 等），合成一个枚举会出现 `kFunc == kExp`——完整字节与类别码互相可以冒充，正是类型化要消除的东西。实施时提请裁定，定为两个枚举。
- `Ptg`（完整 ptg 字节，`std::uint8_t`）32 个成员：原 29 个完整字节常量，加 `emit.cpp` 写出处的三个裸 ptg 字节。`0x24` 是引用类的 ptgRef（类别码 0x04 加 REFERENCE 类位 0x20），`0x25` 是引用类的 ptgArea，`0x42` 是值类的 ptgFuncVar（类别码 0x02 加 VALUE 类位 0x40）；成员名取「规范名加类名」——`kRefReference`、`kAreaReference`、`kFuncVarValue`，因为类别码枚举里已有同名的 `kRef`、`kArea`、`kFuncVar`。
- `PtgKind`（类别码，`std::uint8_t`）14 个成员，`kArray` 到 `kAreaN`。`fn_run_ref` 的参数类型改成 `PtgKind`，调用处显式转换，完整的 ptg 字节传不进去。
- 两个枚举各有一条 `static_assert` 锁定每个成员的取值，另有三条锁定三对关系（`Ptg::kRefReference & 0x1F == PtgKind::kRef` 等），共 49 条。成员名去 `ptg_` 前缀改 `kCamelCase`；`Ast::u1_op` 改成 `Ptg e_op`。使用点：`decode.cpp` 的 `fn_run_control` 五处比较、`fn_run_operator` 24 个 case、`fn_run_ref` 14 个 case；`emit.cpp` 十处写出（`static_cast<std::uint8_t>`）；`parse.cpp` 的 `fn_add_bin` 与六处运算符选择。`fn_run` 主循环的五个判定与两个调用、两个 switch 的结构不变，只改比较与转换的写法。

#### 魔数：全量盘点后按类处理

范围是 `src` 下首方代码。全文扫十六进制字面量加按位运算的使用点，逐条归成四类；改前 806 处（537 行），改后 850 处（581 行）——使用点少了 82 处，枚举定义与 `static_assert` 多了 126 处，散落的字面量收拢到了枚举定义处。

- **有限几个种类的裸数字**改 `enum class`，模型成员的前缀换成 `e_`：`SheetVisibility`（可见、隐藏、深度隐藏；`SheetInfo::e_visibility` 与 xlsx 写侧的 `WriteSheet::e_visibility`）、`SheetKind`（工作表、图表等；`e_type`）、`CellErr`（八个 BIFF 错误码加未知 0xFF；`Cell::e_errcode`、`SeqCell`、xlsx 写侧的 `WriteCell`，以及公式模块的 `Tok::e_err`、`Ast::e_err` 与 `err_text`）、`FontUnderline`、`FontEscapement`、`OleEntryKind`（CFB 目录条目六种）、`ZipMethod`（stored、deflate）、`HashKind`。OOXML 错误串到错误码的三份映射与反向映射随 `CellErr` 改写，写出字节处显式转回无符号整型。
- **一组位标志**用 `enum class` 加按位运算符重载（`|`、`&`、`|=`、`&=`，定义在 `core/model.cpp`）：`ColFlags`（`ColInfoRec::e_flags`：`kHidden` 0x0001、`kUserSet` 0x0002、`kBestFit` 0x0004）与 `FontAttr`（`FontInfo::e_attr` 与 xls 写侧的同名字段：`kItalic` 0x0002、`kStrike` 0x0010、`kOutline` 0x0020、`kShadow` 0x0040）。
- **已是 `constexpr` 具名常量或枚举的**不动：`Record`、各 `ku2_rec_*`、XOR 的三张码表、agile 的三张块密钥、各尺寸上限、zip 与 CFB 的签名和特殊扇区号。
- **仍是裸字面量、判断不属于本票的**两类：写出时内联的格式字段值（BIFF 版本号、BOF 子流类型、记录里的标志字与固定参数、CryptoAPI 与标准加密的算法标识、容器签名），以及函数内部不跨函数边界的格式字段位（BIFF 串标志位、引用字段的相对标志与列掩码、tAttr 类型位、RK 位、FORMULA 结果种类、UTF-8 与 UTF-16 的位模式和码点范围）。前者是具名常量该管的，后者读入、判定、用掉都在同一个函数里，不进模型。
- 从文件读入的字节经 `static_cast` 进入模型，没有对应成员的取值（BIFF 里任意的错误码、字体的保留位）原样保留；可见性越界的校验改为比较底层值。清单外的五项——`FontAttr`、`FontUnderline`、`FontEscapement`、`OleEntryKind`、`ZipMethod`——是盘点时发现的、与点名四处同性质的导出模型成员，经裁定纳入。

#### 哈希：句柄与分派

- 句柄：`HashCtx` 在 `core.cppm` 只有不完整声明，完整定义（内含 `std::unique_ptr<Botan::HashFunction>`）在 `botan.cpp`；调用方只见到 `cppxls::core::HashHandle`（`std::unique_ptr<HashCtx, HashCtxFree>`），删除器 `HashCtxFree` 只含 `operator()`。`botanc` 命名空间里 MD5 与 SHA 的十六个声明从导出面上撤下；AES 与 RC4 的七个声明与垫层定义一字未动，它们的句柄仍是 `void*`，不在票面范围。ADR-0005 的相应表述已改写。
- 分派：归并前每种摘要在垫层有一套四个函数，`crypt.cpp` 用一个布尔分派（删除器、更新、取摘要、创建四处），`ooxml_crypt.cpp` 用三值枚举分派（删除器、创建、更新、取摘要、写入已有缓冲区五处），新增一种摘要要改十余处。归并后垫层只留创建、更新、取摘要三个入口加一个长度查询，种类到 Botan 算法名与摘要长度放在一张表 `karr_hash_spec` 里，更新与取摘要走 Botan 的统一接口、不再分派；表尾一条 `static_assert` 锁住表的行数等于最后一个枚举成员的序号加一。新增一种摘要只改两处：`core.cppm` 的 `HashKind` 与 `botan.cpp` 的表。
- `crypt.cpp` 删去两套句柄盒与删除器及 `fn_hash_*`；`ooxml_crypt.cpp` 删去 `HKind`、`HashFree`、`HashBox` 与四个带 switch 的包装函数。取摘要写入出参 `HashDigest`（64 字节定长数组加实际长度），调用点不写「按种类选长度」的分支。测试的 `t_sha` 原先直接调用四套垫层函数，改为调用三个入口。

#### 热路径与性能对比

热循环里的分支体保持就地展开：`parse_worksheet` 的九个热记录类型、xlsx 两条读路径的单元格循环、`fn_run` 的结构都没有变，类型化只改了比较与转换的写法。`llvm-objdump` 逐函数比较改前改后的基准程序，规范化地址之后 991 个函数里 867 个逐指令相同；xls 读取路径全部相同（`parse_worksheet` 858 条指令、76 次调用），`fn_run` 的 2989 条指令、219 次调用只有两处被调函数的符号名不同，xlsx 侧 `fn_walk_sheet` 多 6 条指令与 3 次调用（列旗标的 `|=` 与错误码）。

绑定性能核的对比分两类格子看。**单峰格**（逐轮读数集中：xlsx 的 full 与 seq 各格、xls 的 dense L、rich、sparse 各格、KDF 段）按中位数与均值比。**多峰格**（xls 的 dense M 与 sst M 的工作表解析阶段、sst L 与 sst M 的 open 阶段）逐轮读数在快慢两个峰之间跳，同一次运行里各计时段各自独立落峰，落峰的比例随加载基址与批次反复，中位数和均值都会被落峰比例左右，不能用来判定回退。

实施时的读数（改前 32 轮、改后 16 轮，按轮交错）是 xlsx 各格持平到快 3.8%、xls 的 dense、rich、sparse 各格在 5% 以内，另有三处超过 5%：xls sst 两档的完整管线慢 7.5% 与 8.9%，KDF 段慢 5.7%。主代理复测三轮（一轮 12 轮与两轮 24 轮；24 轮的两轮加入改前程序的第二份标签作同程序对照，三个程序按拉丁方轮换先后，合并 48 轮）。三个数依次是改前、改后、改前的第二份标签，单位毫秒：

| 格 | 最小值 | 中位数 | 均值 | 结论 |
|---|---|---|---|---|
| KDF | 22.3 / 22.3 / 22.3 | 22.7 / 22.7 / 22.7 | 22.735 / 22.781 / 22.756 | 持平 |
| xlsx 的 full 与 seq 各格 | — | — | 改后快 0.2% 到 3.5%（rich M 的工作表解析快 5% 到 6%） | 持平到略快 |
| xls dense L 工作表解析 | 14.4 / 15.2 / 17.5 | 18.1 / 18.1 / 18.1 | 18.000 / 18.115 / 18.108 | 持平 |
| xls rich L 的 open | 3.9 / 3.9 / 3.9 | 4.2 / 4.0 / 4.2 | 4.275 / 4.083 / 4.256 | 改后快 4% |
| xls sparse 各格 | — | — | 相差 2% 以内 | 持平 |
| xls sst L 的 open（多峰） | 17.7 / 17.6 / 17.3 | 19.75 / 20.0 / 19.8 | 20.810 / 20.442 / 20.490 | 持平 |
| xls sst M 的 open（多峰） | 1.9 / 1.8 / 1.8 | 2.0 / 2.1 / 2.1 | 2.198 / 2.098 / 2.188 | 改后均值快 4% |
| xls sst M 工作表解析（多峰） | 1.6 / 1.6 / 1.7 | 1.8 / 1.85 / 1.85 | 1.881 / 1.973 / 1.910 | 均值慢 5% 与 3%，固定基址的对照里反转 |
| xls dense M 工作表解析（多峰） | 2.1 / 2.2 / 2.2 | 3.9 / 4.0 / 3.8 | 3.598 / 3.821 / 3.579 | 均值慢 6% 与 7%，固定基址的对照里不成立 |

KDF 的 5.7% 在三轮复测里都没有再出现；固定加载基址的对照里，改后对改前在两个基址上是 +0.3% 与 −0.7%。

多峰格追查到底，结论是不是回退：

- **落峰的比例随加载基址反复。** 随机基址下的 48 轮里，dense M 的工作表解析落慢峰（3.5 毫秒以上）的次数是改后 41 次、改前 34 次与 33 次。把改前、改后两个程序固定到同一个加载基址（改 PE 头关闭地址随机化并应用重定位表）各跑 12 轮：基址 `0x140010000` 上是改前 6 次、改后 2 次（均值 3.508 对 2.958）；基址 `0x140040000` 上是 7 次对 7 次（均值 3.600 对 3.583）。sst M 的工作表解析在这两个基址上都是改后更快（均值 2.000 对 1.892、2.133 对 1.817）。随机基址下看到的「改后更常落慢峰」，换一组基址就反过来或消失。
- **多峰的来源不是映像或堆的地址。** 基址固定之后同一程序连跑 12 次，dense M 的工作表解析仍在 2.4 与 4.5 毫秒之间跳、sst L 的 open 阶段在 17 与 24 毫秒之间跳；其中两次运行的默认堆地址也相同，读数照样一快一慢。最符合的解释是每次运行拿到的物理页帧不同带来的缓存映射差异，用户态控制不了。
- **同一段代码在大语料上没有差异。** dense L 与 dense M 走同一段 `parse_worksheet`、同样的记录类型，L 档（32 万格，是 M 档的四倍）读数单峰，改前改后均值相差不到 1%，固定基址的两个对照里也是 0.8% 与 0.5% 以内；xls 读取路径的函数反汇编逐条相同（`parse_worksheet` 858 条指令、76 次调用）。

判法随之更正：上一节写的「双峰分布以中位数为准」不成立，多峰格只按最小值与更大语料的同路径格子对照；单峰格仍按中位数比。

#### 等价性验证与构建

改前在三编排各保存可执行文件与输出，改后三编排各自比对，全部一致：`xls_unit --all` 与 `--list` 的输出逐字节相同，用例数 184 不变；`xls_write_demo` 的三份明文产物与 `xls_xlsx_write_demo` 的产物 sha256 相同，带随机盐的加密产物比对解密后的转储也相同；`xls_csv_dump` 对六个明文夹具（默认与 `--fast` 各一次）、两个加密夹具与三个演示产物的转储逐字节相同；`xls_fuzz_xml_truncate` 的输入数与切点数相同；加密的已知答案向量与回环用例原样通过。

三编排增量构建零告警，ctest 176/176 全绿 ×3（基线 11.57s / ASan 66.27s / 硬化 13.78s），无消毒器输出。不新增用例。主代理复核时三编排清空重编，各 129 步、零告警，ctest 176/176 全绿 ×3（基线 14.00s / ASan 63.45s / 硬化 13.86s）；基线编排上改前改后的等价性抽查另做一遍——`xls_unit --all` 与 `--list`、四个明文示例产物、带随机盐的加密产物的交叉解密转储、八个夹具与演示产物的 25 份转储（含无密码与错误密码的失败输出）、模糊扫描输出，全部逐字节相同。

### xlsx 两条读路径共用内部层（issue #35）

xlsx 有两条互相独立的读路径——完整管线（`load_xlsx` 打开并建好 `Workbook`，之后 `parse_xlsx_worksheet` 逐表解析）与顺序流式（`seq_open_*` → `seq_sheet_next` → `seq_cell_next`，不建网格）。拆文件（issue #33）之后，两条路径之间仍有九项内部函数各写一遍，OOXML 错误串与错误码的对应另有三份；第十九轮的缺陷 #62 就是前两份各写一遍、同时写错。本票把它们合并成一份共用的内部层，行为不变，以改前改后同一组可执行输出的逐字节比对代替红灯。10 文件 +528/−677。

#### 落脚点与声明的放置

- `src/xlsx/reader_xml.cpp` 改名为 `reader_common.cpp`。它本来就是两条读路径共用的那一份（`fn_fail`、`fn_root`、`fn_skip_subtree`、`fn_read_text`、`fn_read_part` 的定义都在这里），名字改成与职责相符，合并出的函数全部放进这个文件。
- 七条声明进 `xlsx.cppm` 的非导出段，与 issue #33 里那四个函数同一处理：`fn_xml_open_part`、`fn_walk_content_types`、`fn_walk_rels`、`fn_walk_sst`、`fn_check_password` 与两个查表函数 `fn_err_code`、`fn_err_text`——`reader_workbook.cpp` 与 `seq.cpp` 都要调用。只被这一个实现单元用的留在它的匿名命名空间里：`fn_zip_part`（只被 `fn_read_part` 用）、`fn_percent_decode` 与 `fn_norm_part`（只被 `fn_walk_rels` 与 `fn_walk_content_types` 用）、`ku4SstReserveCap` 与错误码表。非导出段由 32 行增至 55 行。
- `seq.cpp` 与 `reader_workbook.cpp` 里同名同签名的匿名命名空间副本，与进了接口单元非导出段的共用声明在重载解析上二义、编译失败，是预期现象；做法是删掉副本、改用共用声明，不用改名或 `inline` 绕开。
- `export` 块不变：`SeqStream` 的成员 `vec_part` 保留——合并后它没有任何读写，保留的原因见「性能对比」一节。`CMakeLists.txt` 的源文件清单同步改名。

#### 逐项合并

动手前按顶层块抽取两处函数体逐对比对，再动手：`fn_zip_part`、`fn_norm_part`、`fn_check_password`、`ku4SstReserveCap` 两处逐字相同；`fn_walk_rels` 与 `fn_walk_sst` 除目标容器外只有换行位置不同；`fn_walk_content_types` 与 `fn_walk_types` 名字不同、逻辑相同；`fn_percent_decode` 两处实现不同。合并是脚本按顶层块做的文本级搬动，被搬动的函数体逐字节不变；差异只在下表写明的地方。

| 合并前 | 合并后 | 差异的处理 |
|---|---|---|
| `fn_zip_part`：`reader_xml.cpp` 与 `seq.cpp` 的匿名命名空间，逐字相同 | `reader_common.cpp` 匿名命名空间 | 保留一份。合并后只被同文件的 `fn_read_part` 用，不进接口单元 |
| `fn_percent_decode`：`reader_workbook.cpp`（`std::from_chars` 解两位十六进制）、`seq.cpp`（`fn_hex_val` 手写逐字符） | `reader_common.cpp` 匿名命名空间 | 采用完整管线的 `from_chars` 版，`fn_hex_val` 删除；两版等价见下一节 |
| `fn_norm_part`：两处逐字相同 | `reader_common.cpp` 匿名命名空间 | 保留一份 |
| `fn_xml_open_part`（`reader_workbook.cpp`，经 `fn_read_part`）、`fn_open_part`（`seq.cpp`，多一个出参 `vec_store`） | `fn_xml_open_part`，声明进接口单元 | 取完整管线的那一份，函数体原样。`XmlCursor` 自己持有字节副本，顺序流式多留的那一份没有读者：五处调用去掉第三个实参，`fn_seq_init_parts` 收尾的 `clear()`、`shrink_to_fit()` 删去；成员 `SeqStream::vec_part` 保留，原因见「性能对比」 |
| `fn_walk_content_types`（`reader_workbook.cpp`）、`fn_walk_types`（`seq.cpp`），名字不同、逻辑相同 | `fn_walk_content_types`，声明进接口单元 | 名字取完整管线的，函数体也保留完整管线那份；两处调用点各自是否先走 `fn_root` 保持原样 |
| `fn_walk_rels`：两处只差一处换行 | `reader_common.cpp`，声明进接口单元 | 保留完整管线那份 |
| `fn_walk_sst`：两处只差目标容器 | `reader_common.cpp`，声明进接口单元 | 容器作为参数 `std::vector<std::string>& vec_sst`，函数体保留完整管线那份，循环体原样 |
| `fn_check_password`：两处逐字相同 | `reader_common.cpp`，声明进接口单元 | 保留一份 |
| `ku4SstReserveCap`：两处相同 | `reader_common.cpp` 匿名命名空间 | 保留一份 |
| 错误串与错误码的对应三份：`reader_sheet.cpp` 的 `fn_err_code`、`seq.cpp` 的 `fn_fill_dispatch` 里的内联比较链、`writer.cpp` 的 `fn_err_text` | 一张表 `karr_err_text` 与两个查表函数 | 三处调用点都改用查表函数，见「错误码表合成一张」 |

`fn_walk_workbook` 与 `fn_walk_sheets` 不合并：前者还读 `state`、`bookViews`/`activeTab` 并建 `SheetInfo`，不是同体。`fn_open_xlsx` 与 `fn_seq_prepare` 只是前半段相像，归 issue #36。

行数：`reader_xml.cpp` 158 → `reader_common.cpp` 387，`reader_workbook.cpp` 847 → 647，`reader_sheet.cpp` 730 → 702，`seq.cpp` 844 → 587，`writer.cpp` 573 → 550，五个实现单元合计 3152 → 2873 行，库内 27 个实现单元合计 11517 → 11238 行；`xlsx.cppm` 208 → 231，增的 23 行都在非导出段（32 → 55 行）。`seq.cpp` 匿名命名空间删去十个顶层块后剩十二个，`reader_workbook.cpp` 删去八个后剩八个，都仍有调用者。

#### `fn_percent_decode`：两版实现不同，先证等价

两版函数体原样抄进一个临时程序（不入库），用与项目相同的编译器与标准库编译，对同一组输入比较输出：点名的 54 组输入、全部 256 个 `%XX` 的大小写四种组合、全部 256 个串尾不完整的 `%X`、`%` 后任取两个字节的全部 65536 组（其后再加一个字符的另有 65536 组）、16 字节字母表长度 1 到 4 的全部串各以裸串与加 `xl/` 前缀、加 `.xml` 后缀三种形态共 209712 组、伪随机串 40 万组，合计 742118 组，输出全部相同，其中 16520 组确实发生了解码。`%GG`、`%0G`、`%-1`、`%+1`、`% 1` 两版都不解码；`%0x`、`%0x1` 两版都不解码（`from_chars` 不识别 `0x` 前缀）；`%00` 两版都解码成零字节；`%4`、`%` 与 `%` 后跟多字节 UTF-8 字节的两版都原样保留。逐组数字与关键样例的输出见报告附录。

#### 错误码表合成一张

一张 `constexpr` 表放在 `reader_common.cpp` 的匿名命名空间里，八个条目按 [MS-XLS] 的错误码序排列（0x00、0x07、0x0F、0x17、0x1D、0x24、0x2A、0x2B），元素是错误串与 `core::CellErr` 的配对；两个查表方向各一个小函数，声明进接口单元：`fn_err_code` 错误串到错误码，表外的串给 `kUnknown`；`fn_err_text` 错误码到错误串，表外的码返回空指针。

| 调用点 | 改前 | 改后 |
|---|---|---|
| `reader_sheet.cpp` 的 `fn_cell_set_value`（完整管线读侧） | 同文件匿名命名空间里的 `fn_err_code`，八条 `if` 比较 | 调共用的 `fn_err_code`，调用写法不变，原定义删除 |
| `seq.cpp` 的 `fn_fill_dispatch`（顺序流式） | 十九行 `if` / `else if` 内联比较链 | 一行 `cell.e_errcode = fn_err_code(str_v);` |
| `writer.cpp` 的 `fn_validate` 与 `fn_part_sheet`（写侧） | 同文件匿名命名空间里的 `fn_err_text`，一条 `switch` | 调共用的 `fn_err_text`，调用写法不变，原定义删除 |

新旧映射的等价同样用临时程序验证：错误串到错误码方向 30048301 组输入（点名的 46 组、全部单字节串、全部两字节串、31 字符字母表长度 3 到 5 的全部串、伪随机串 40 万组），旧的完整管线版、旧的顺序流式比较链、新的查表函数三者输出全部相同；错误码到错误串方向对全部 256 个底层值，旧 `fn_err_text` 与新查表函数同为空指针或指向同一文本。公式模块的 `err_text`（`src/formula/func_table.cpp`）不动：它是公式字面量的词法与解码用的另一张表，只有错误码到文本的方向、没有 `#GETTING_DATA`，前七个文本与这张表相同。

#### 必须原样保留的行为

- 关系目标没有在内容类型里声明的表：完整管线保留该表并在取表时报 `kStreamNotFound`，顺序流式把它过滤掉。过滤逻辑各在 `load_xlsx` 与 `fn_seq_init_parts`，不在合并范围内，没有动。
- `fn_read_text` 的嵌套深度守卫与 `<rPh>` 跳过、`fn_walk_sst` 里的 `<rPh>` 跳过：函数体原样搬动。
- 密码校验的时机：两个文件入口在读文件之前先校验密码，`open_xlsx_file` 与 `seq_open_file` 没有动。
- 快速模式（`eFastRead`）下 styles 只解析 numFmts 与 cellXfs：`load_xlsx` 的分支没有动。
- 两处调用 `fn_walk_content_types` 时，完整管线先走 `fn_root`、顺序流式不走（根元素 `Types` 不是 `Override`，被循环跳过），各自保持原样。

#### 热路径

合并的是整函数一份的函数，每次打开各调用一次；`fn_walk_sst` 与 `fn_read_text` 的内层循环、两条路径的单元格循环都没有改写。共用后从同单元可内联变成跨单元真实调用的只出现在每次打开调用一次的地方。单元格循环里唯一的变化是错误码：完整管线 `fn_cell_set_value` 里原先同单元内联的 `fn_err_code`、顺序流式 `fn_fill_dispatch` 里的内联比较链，改成对共用查表函数的一次调用，只在类型为 `e` 的单元格上发生。

#### 等价性验证

改前三编排各保存可执行文件并各跑一遍，改后三编排各自比对，全部一致：`xls_unit --all` 与 `--list` 的输出逐字节相同，用例数 184 不变（其中 14 个用例直接调用顺序流式接口，`bench_corpus` 是两条路径全形态乘档位的对拍）；`xls_write_demo` 的三份明文产物与 `xls_xlsx_write_demo` 的产物 sha256 相同，带随机盐的加密产物比对解密后的转储也相同；`xls_csv_dump` 对六个明文夹具（默认与 `--fast` 各一次）、两个加密夹具（各含 `--fast`）与演示产物的 21 份转储，以及加密产物带密码与不带密码的两份转储，逐字节相同；`xls_fuzz_xml_truncate` 的输入数与切点数相同；`xls_bench_xlsx` 的 49 行非计时行（各语料的部件大小与格数）相同。函数级的两份证据是上面两节。三编排各 34 项一致。

现有用例对合并后的行为有两处覆盖不到，记在这里供后续补用例：百分号编码的部件名没有用例（`Test/unit.cpp` 里没有 `%XX` 形态的 `Target` 或 `PartName`，`xlsx_relup` 只覆盖 `..` 路径）；错误码表的八个条目里用例只断言到 `#DIV/0!`（两条读路径）与 `#GETTING_DATA`（写出后由完整管线读回），其余六个在两条读路径上都没有断言。

#### 性能对比

绑定性能核，三方交错、按拉丁方轮换先后，做了三组：最终形态的正式基准 24 轮（A 改前、B 改后、C 改前的第二份标签）；高精度对照 24 轮（把基准程序的打印精度从 0.1 ms 提到 0.001 ms，只改格式串，改前与改后两份程序用同一处改动；A′、B′、C′）；一组定位用的三方对照 12 轮（改前、第一版改后、最终版改后）。本票触动热路径的地方有四处：LABEL 与 STRING 的取串（`fn_sheet_cell_text` 多两个偏移实参）、rgce 取段、xlsx 写出的文本门、KDF 迭代体里的 `hash_final`。没有增删任何数据成员，`SeqStream::vec_part` 保留。

**机器码对照。** 规范化地址之后，正式基准程序里 976 个函数中 876 个逐指令相同。指令数变化的只有本票改到的地方：`parse_worksheet` 858 → 868 条、76 → 75 次调用（取串调用多传两个立即数，rgce 取段由三份内联的骨架变成对 `fn_rgce_segment` 的调用），`fn_entity` 248 → 218 条，`hash_final` 115 → 37 条，`fn_run` 2989 → 2865 条、219 → 205 次调用（两份读串循环内联成一份），`zip_read` 282 → 283 条、`zip_open_owned` 583 → 577 条（`fn_u2`、`fn_u4` 的调用点改写）。`xml_next`、`fn_scan_*`、`fn_text_valid`、`fn_store`、`fn_reset`、`rec_next`、`seq_cell_next`、`fn_walk_sheet`、`fn_read_text`、`fn_spin_hash`、`ole::open_owned`、`ole::read_stream` 逐指令相同。地址上，链接顺序在前的目标文件的代码量变了，`core` 各函数随之移动，相对 64 字节边界的位置也变了（见下面「纯步进格的定位」）。

**KDF 段**改后快 16.0% 与 16.6%：中位数 26.3 → 22.1 对 26.5 毫秒，改后 24 轮的最大值 24.3 低于两份改前的中位数，两组读数不重叠。迭代体的两次更新、一次取摘要没有变，省掉的是 `hash_final` 里 Botan `secure_vector` 的一次构造与一次逐字节拷贝。

**正式基准 24 轮**的单峰格。三个数依次是改前、改后、改前的第二份标签，单位毫秒：

| 格 | 最小值 | 中位数 | 均值 | 中位数差 B/A、B/C |
|---|---|---|---|---|
| KDF | 23 / 19.2 / 23 | 26.3 / 22.1 / 26.5 | 25.8 / 21.85 / 26.26 | −16.0%、−16.6% |
| xlsx dense L 的工作表解析 | 127.5 / 132.5 / 125.7 | 145.25 / 147.9 / 145.65 | 143 / 146.8 / 142.3 | +1.8%、+1.5% |
| xlsx dense L 的 seq | 78.4 / 83 / 78.8 | 87.4 / 92.2 / 89.55 | 85.77 / 91.03 / 87.89 | +5.5%、+3.0% |
| xlsx sst L 的 open | 70.7 / 71.4 / 69.6 | 78.95 / 81.65 / 80 | 78.44 / 80.7 / 79.15 | +3.4%、+2.1% |
| xlsx sst L 的工作表解析 | 211.1 / 213.4 / 211.3 | 239.35 / 247 / 237.75 | 237.1 / 243.9 / 236.1 | +3.2%、+3.9% |
| xlsx sst L 的 seq | 205.8 / 215.6 / 204.5 | 237.75 / 240.85 / 234 | 232.2 / 236.7 / 229.9 | +1.3%、+2.9% |
| xlsx rich L 的 open | 62.6 / 62.6 / 64 | 70.6 / 72.75 / 70.9 | 69.87 / 71.86 / 69.66 | +3.0%、+2.6% |
| xlsx rich L 的工作表解析 | 11.6 / 11.3 / 11.5 | 12.9 / 13.3 / 12.8 | 13.03 / 13.29 / 13.04 | +3.1%、+3.9% |
| xlsx rich L 的 seq | 69.8 / 70.9 / 71.4 | 80.3 / 82.85 / 80.05 | 78.7 / 80.88 / 78.25 | +3.2%、+3.5% |
| xlsx sparse L 的工作表解析 | 8.4 / 8.6 / 8.4 | 9.6 / 9.8 / 9.75 | 9.754 / 9.775 / 9.863 | +2.1%、+0.5% |
| xls dense L 的工作表解析 | 17.3 / 15 / 17.7 | 20.1 / 20.9 / 20.4 | 20.02 / 20.61 / 19.95 | +4.0%、+2.5% |
| xls sst L 的工作表解析 | 27.5 / 27.2 / 28.5 | 30.6 / 31.8 / 31.7 | 31.08 / 31.69 / 31.95 | +3.9%、+0.3% |
| xls rich L 的工作表解析 | 0.8 / 0.8 / 0.8 | 0.9 / 0.8 / 0.9 | 0.875 / 0.8542 / 0.8708 | −11.1%、−11.1% |
| xls sparse L 的工作表解析 | 0.7 / 0.7 / 0.7 | 0.7 / 0.7 / 0.7 | 0.7333 / 0.7333 / 0.7542 | 0.0%、0.0% |
| xlsx M 档其余各格的工作表解析、seq、容器解包与纯步进 | — | — | — | 持平到 +5.2%（`sst M` 的工作表解析 +5.2%、+3.5%，`dense M` 的纯步进 +4.5%、+3.4%）；`rich M` 的工作表解析 1.3 → 1.5 对 1.4，逐轮读数在 1.2 到 1.7 之间散布，高精度下是 −5.0%、−8.4% |

**纯步进格的定位。** 「纯步进」一段（`zip_read` 加 `xml_next` 循环，不含任何本票改动的逻辑）在正式程序里偏慢：`xlsx sst L` 的纯步进中位数 141.15 → 148.85 对 140.1（+5.5%、+6.2%，均值 +8.4%、+8.4%），`dense L` 54.65 → 58.25 对 55.5（+6.6%、+5.0%），`rich L` 54.3 → 56.85 对 53.95（+4.7%、+5.4%）。这不是代码造成的，证据有三：

- 地址。改前 → 本票第一版（未补回 SHAREDFMLA 与 ARRAY 的游标推进，两处块密钥函数用的是 `core::u4_put`）：`xml_next`、`xml_open`、`fn_scan_start_tag` 相对 64 字节边界的余数与改前相同（16、48、32）。第一版 → 最终版：这三个函数整体后移 16 字节（余数变成 32、0、48），其余 `core` 函数同样平移。平移的来源是 `fn_sheet_on_shareddef` 补回游标推进之后目标代码多出 16 字节——`src/xls/reader_sheet.cpp` 的目标文件在可执行文件里排在 `core` 之前，紧跟其后的 `fn_find` 由 0x14001a3f0 变成 0x14001a400，其后所有函数跟着后移；两处块密钥函数的写法不影响任何地址（另构建过把它们恢复成 `core::u4_put` 的版本，与最终版的 1005 个函数地址逐一相同）。两版之间 976 个函数里 952 个逐指令相同，不同的 24 个里 21 个只是导入桩的相对地址，真正的代码变化只有三个库函数（`fn_sheet_on_shareddef`、`rc4_block_key`、`fn_rc4_key`，都在 RC4 解密与 xls 的 SHAREDFMLA/ARRAY 路径上），纯步进路径上没有任何变化。
- 同一批次的三方对照 12 轮（改前、第一版、最终版）：第一版的纯步进对改前持平——`sst L` 146.55 → 147.7（+0.8%），`dense L` 56.85 → 57.45（+1.1%），`rich L` 55.85 → 56.75（+1.6%）；最终版比第一版慢 2.6% 到 5.3%——`sst L` 155.25（对改前 +5.9%），`rich L` 59.2（+6.0%），`dense L` 58.95（+3.7%），`rich M` 的纯步进 6.6 → 6.95。不含 `core` 步进函数的格子三个程序相同：容器解包 `sst L` 22.75 / 23.15 / 23，`dense L` 8.8 / 8.85 / 8.85，`rich L` 6.5 / 6.5 / 6.5；KDF 27.05 / 23.1 / 22.9。
- 换一种可执行文件布局，同一对库代码的差值就变了：高精度程序里 `core` 的函数前移 2928 字节，同样的三个纯步进格是 +1.4%、+1.3%（中位数 138.31 → 140.26 对 138.48），+3.2%、+2.6%（52.14 → 53.81 对 52.45），+0.7%、+0.6%（53.17 → 53.51 对 53.2）。

这就是票 24 查实的现象——`core` 的 XML 步进函数对 16 字节的地址平移敏感——在本票上的又一次呈现，这次触发它的是一处必要的正确性修复（补回游标推进）带来的 16 字节。对齐由链接顺序在前的各个目标文件的代码量共同决定，不随某一处的写法走：把两处块密钥函数恢复成 `core::u4_put` 的那一版，`xml_next` 仍在余 32 的位置，12 轮对照里纯步进同样偏慢（`sst L` +5.9%、+5.7%，`dense L` +5.1%、+5.6%，`rich L` +3.8%、+3.7%）。消除它只有两条路：人为增删无关代码把地址凑回去，或者给热函数加对齐属性；前者是对齐实验，后者是编译器扩展，都没有做。`core` 步进函数的地址敏感性连同「是否固定对齐」提请裁定。

**高精度对照 24 轮。** 第一轮复核时，0.1 ms 打印精度下有五格的读数卡在量化边界上判不了（`xlsx rich S` 的工作表解析与纯步进、`xlsx sst S` 的容器解包、`xls dense S` 的工作表解析、`xls dense L` 的纯步进）。把打印精度提到 0.001 ms 之后（改前程序用 `git worktree` 检出 `a040f02d` 后完整构建，两份程序用同一处格式改动），五格都没有回退：

| 格 | 最小值 | 中位数 | 均值 | 中位数差 B′/A′、B′/C′ |
|---|---|---|---|---|
| `xlsx rich S` 的工作表解析 | 0.143 / 0.142 / 0.143 | 0.147 / 0.144 / 0.147 | 0.148 / 0.145 / 0.1479 | −2.0%、−2.0% |
| `xlsx rich S` 的纯步进 | 0.735 / 0.722 / 0.726 | 0.7595 / 0.76 / 0.7535 | 0.7686 / 0.7623 / 0.7605 | +0.1%、+0.9% |
| `xlsx sst S` 的容器解包 | 0.273 / 0.271 / 0.271 | 0.33 / 0.3255 / 0.332 | 0.3258 / 0.3263 / 0.3301 | −1.4%、−2.0% |
| `xls dense S` 的工作表解析 | 0.501 / 0.493 / 0.517 | 0.6275 / 0.5825 / 0.618 | 0.6308 / 0.6163 / 0.6473 | −7.2%、−5.7% |
| `xls dense L` 的纯步进 | 0.351 / 0.284 / 0.312 | 0.4395 / 0.4155 / 0.4375 | 0.4563 / 0.416 / 0.4415 | −5.5%、−5.0% |

`xlsx rich S` 的工作表解析真值 0.147 ms，落在 0.15 的舍入边界之下，0.1 ms 打印时在 0.1 与 0.2 之间跳，才有了「+100%」；`xls dense S` 的工作表解析逐轮读数在 0.5 到 0.9 之间散布（标准差约为中位数的 15% 到 20%），两个中位数都在散布范围之内。大语料的同路径格子在高精度程序里同样持平：`xlsx rich L` 的工作表解析 +0.2%、−0.1%，`rich M` −5.0%、−8.4%，`rich L` 的纯步进 +0.7%、+0.6%，`rich M` 的纯步进 +0.1%、−0.6%，`sst L` 的容器解包 −0.2%、+0.3%，`dense L` 的容器解包 +0.7%、−0.3%，`xls dense L` 的工作表解析 −1.0%、+0.1%。高精度 24 轮里读数不小于 0.5 ms 的 86 个格子中，没有一格改后比两份改前标签的中位数都慢 5% 以上；偏慢最多的是 `xls sst L` 的纯步进（+3.0%、+5.0%，是两个 20 ms 级读数相减的差值，逐轮散布 17% 到 21%）与 `xlsx dense` 三档的纯步进（+3% 上下）。读数不到 0.05 ms 的格子差 1 到 20 微秒，百分比没有意义。

**打印精度不足的格子。** 正式程序里 S 档有几格的中位数差超过 5%——`xlsx rich S` 的工作表解析 0.1 / 0.2 / 0.1、`rich S` 的纯步进 0.7 / 0.8 / 0.7、`sst S` 的纯步进 2 / 2.1 / 2、`xls dense S` 的工作表解析 0.6 / 0.7 / 0.7——读数在两个相邻的打印值之间跳，高精度对照已证明它们不是回退。

**多峰格**（四个已知的多峰格）的逐轮读数在快慢两簇之间跳，中位数随落峰比例左右，只看最小值与更大语料的同路径格子：

| 格 | 最小值 | 中位数 | 中位数差 B/A、B/C | 更大语料的同路径格子 |
|---|---|---|---|---|
| xls dense M 的工作表解析 | 2.5 / 2.4 / 2.5 | 3.95 / 4.2 / 4.25 | +6.3%、−1.2% | dense L +4.0%、+2.5% |
| xls sst M 的工作表解析 | 1.7 / 1.7 / 1.7 | 1.9 / 2.05 / 1.8 | +7.9%、+13.9% | sst L +3.9%、+0.3% |
| xls sst L 的 open | 19 / 17.6 / 18 | 22.3 / 24 / 20.85 | +7.6%、+15.1% | — |
| xls sst M 的 open | 1.8 / 1.9 / 1.9 | 2.45 / 2.25 / 2.3 | −8.2%、−2.2% | — |

多峰格的判法同票 34、票 35 的记录：三个标签的方向不一致，不单独判定。

#### 构建

三编排增量构建零告警，ctest 176/176 全绿 ×3（基线 11.53s / ASan 45.76s / 硬化 11.26s），无消毒器输出。不新增用例。

### 去重、入口收敛与死代码清理（issue #36）

阶段④的收尾：把前几轮之后剩余的重复与冗余清掉。除三处点名的行为变化（xls 越界工作表索引的错误码、打开与写出入口的形态、`[Content_Types].xml` 里空 `PartName` 的未定义行为）之外行为不变，以改前改后同一组可执行输出的逐字节比对代替红灯。40 文件 +1310/−1132。

#### 入口收敛

| 入口 | 改前 | 改后 | 调用点 |
|---|---|---|---|
| `xls::open_workbook_file/buffer/owned` | 每来源 4 个重载（无参、带 `OpenMode`、带密码、带两者），共 12 个，其中 9 个是纯转发 | 每来源 1 个：首参之后是 `OpenMode e_mode = eFull` 与 `std::string_view str_password = {}`，共 3 个，与 xlsx 的 `open_xlsx_*` 同一形态 | 库内与其余 34 处不动；`Test/unit.cpp` 两处 `(来源, 密码)` 形态的调用（`case_crypt_roundtrip`、`case_crypt_errors`）在密码前插入 `OpenMode::eFull` |
| `xls::write_workbook_bytes/file` | 每来源 4 个，共 8 个，其中 6 个是纯转发 | 无密码的两个并成带默认值的 `SaveMode e_mode = eFull`；带密码的三个保持原样，共 6 个 | 零改动 |
| `xlsx::seq_open_file/buffer/owned` | 每来源 1 个，密码形参没有默认值 | 密码形参补默认值 `{}` | 零改动（调用点全是两实参） |

- 写出入口没有收成每来源一个函数。现在「不给密码」是明文写出，「显式给空密码」报 `kInvalid`「password must not be empty」（两处用例锁定），带默认参数的单个函数分不出这两种调用。两个带密码实现里逐字相同的 8 行密码校验收成 `fn_write_password`。要不要进一步合并、代价如何，留给用户裁定（见报告）。
- 入口内部的重复。xls 三个读入口的主体（密码校验、错误传播、密码转 UTF-16）收成一个 `fn_open_workbook`，取 `OleFile` 的方式作为 lambda 实参传入，文件入口仍在读文件之前校验密码。xlsx 侧 `open_xlsx_file` 在读文件之前校验一遍密码、`fn_open_xlsx` 开头又校验一遍，`seq_open_file` 经 `seq_open_owned` 同样两遍；改后每个入口恰好校验一遍、时机不变——两个文件入口经 `fn_read_file_pw`（校验密码加读文件，两条读路径共用，声明进接口单元非导出段），缓冲与所有权入口各自校验后进不校验密码的内部函数。「容器嗅探、明文却给密码报 `kUnsupportedEncryption`、加密容器交 `xlsx_container_to_zip`」原先在 `fn_open_xlsx` 与 `fn_seq_prepare` 各写一遍，收成 `fn_pkg_to_zip`（同样进非导出段），`fn_seq_prepare` 删除；`seq_open_owned` 的主体移进 `fn_seq_open`，三个 seq 入口共用。
- 与票面的出入两处：票面写「既有调用点无需改动」，读入口收敛后 `Test/unit.cpp` 有两处调用必须调整；票面验收写「打开与写出入口每种来源各一个函数」，写出入口只能收到 6 个。

#### 删掉的零调用方函数与补测

- 删除三个全仓无人调用的导出函数（声明与定义）：`formula::function_name`、`formula::function_index`、`ole::open_file`。删后 `fn_def_name`（`parse.cpp` 一处）与 `fn_def`（`decode.cpp` 两处）仍有调用者，`core::read_file_bytes` 另有多处使用，没有连带产生新的零调用方。两套脚本（按定义与声明的书写形态识别的严格版、只认函数头的宽松版）在工作区重扫，首方代码没有零调用方的函数；运算符脚本覆盖不到，单独核对。
- issue #34 新增的八个位标志运算符里有四个全仓零调用（`ColFlags` 的 `operator|`、`operator&`，`FontAttr` 与 `ColFlags` 的 `operator&=`）。它们是成组提供的 API，不删，在既有用例里补断言：`case_xlsx_read_semantics` 的列旗标断言用读到的 `e_flags` 做 `& kHidden`、`| kUserSet` 与 `&=`，期望值由表中的旗标字面值按位算出；`case_xlsx_fonts` 用读到的 `e_attr` 做 `&=`。两轮变异检验（临时把两组 `operator&`、`ColFlags` 的 `operator|` 与两个 `operator&=` 改坏）这两个用例都转红，恢复后全绿。
- `core::to_string(ErrorCode)` 改名 `error_text`：与 `std::to_string` 同名，导入 `cppxls.core` 的翻译单元里无限定调用会二义。声明、定义与测试、示例里的 41 处限定调用一并改名，库内没有调用。

#### 加密模块的去重

| 重复 | 改前 | 改后 |
|---|---|---|
| Agile 块密钥 | `fn_agile_decrypt` 里连着三段（验证子输入、验证子值、密钥值），`ooxml_agile_key` 里第四段，每段「`fn_hash` 之后 `fn_key_bytes` 取前若干字节」各写一遍 | `fn_block_key(e_hash, sp_h, st_key, sp_blk)`，四个调用点；`fn_key_bytes` 的截断搬进函数后没有调用者，删除 |
| Standard 密钥派生 | `fn_standard_decrypt` 与 `ooxml_standard_key` 各一份「迭代哈希、`H(h, u32(0))`、X.2 扩展」 | `fn_std_key(sp_pw16, sp_salt, u4_keybits)`，两个调用点 |
| RC4 块密钥 | `apply_rc4` 与 `verify_password` 逐字相同的「按加密种类选密钥并定长度」（含 40 位密钥补零） | `fn_rc4_key`，返回密钥数组加有效长度（`Rc4Key`），两个调用点 |
| FILEPASS 记录 | 解密与加密各 7 行「找记录、取记录体、解析」 | `fn_file_pass_info`，两个调用点；没找到时返回空，由调用方决定是不加密还是报错 |
| u32 转小端 4 字节 | `capi_block_key` 与 `rc4_block_key` 各手写 4 行 | 不合并，维持原样（原因见表后） |
| 密码的 UTF-16 码元转小端字节 | `crypt.cpp` 的 `pw16_bytes` 与 `ooxml_crypt.cpp` 的 `fn_pw16` 循环体逐字相同 | 一份 `fn_pw16_units`，声明进接口单元非导出段；`fn_pw16` 只剩「转 UTF-16 再调用」一行 |

- 句柄：`AesCtx`、`Rc4Ctx` 在 `core.cppm` 只有不完整声明，完整定义（各含一个 Botan 智能指针）在 `botan.cpp`，调用方只见到 `AesHandle`、`Rc4Handle`；创建与使用各只有一个入口。`crypt.cpp` 的 `Rc4CtxFree`/`Rc4Ctx` 与 `ooxml_crypt.cpp` 的 `AesFree`/`AesBox` 以及五个转发包装（`fn_aes_new`、`fn_ecb_dec`、`fn_rc4_new`、`fn_rc4_next`、`fn_rc4_keystream`）删除，调用点直接写归并后的入口。`export namespace cppxls::core::botanc` 整块撤下；`aes_ecb_enc` 库内不用、测试合成加密夹具要用，保留在 `cppxls::core` 里。ADR-0005 的相应表述改写。
- `hash_final`：原来接下 Botan 返回的 `secure_vector` 再逐字节转进 `HashDigest`，每次调用一次堆分配；现在直接写进 `dig.arr`，`st_size` 取 `output_length()`。写入用的是 Botan 的 `final(uint8_t*)` 重载而不是 `final(std::span<uint8_t>)`——后者要把 `std::array<std::byte, 64>` 的首地址转成 `std::span<std::uint8_t>`，只能两参构造，实测触发 `-Wunsafe-buffer-usage-in-container`，与零告警冲突；两个重载在 Botan 里走同一条 `final_result`，同样不分配。KDF 迭代体的结构（两次更新、一次取摘要）不变，加密的已知答案向量与回环用例原样通过。
- 没有合并的一处：`md5_span`/`sha1_span` 对 `fn_hash`。前两个返回定长 `std::array`，是 `rc4_block_key`、`capi_block_key` 公开签名的一部分；合并要加一层把 `HashDigest` 拷成定长数组的适配，调用点从一行变两行，比现在更碎；它们不在迭代循环里，没有收益。
- 两处手写的 u32 转小端没有换成 `core::u4_put`：它是往 `OutBytes` 的 `std::vector` 追加的写助手，不是写定长数组的，换过去会让这两个函数多出堆分配（`capi_block_key` 一次、`rc4_block_key` 两次），而它们在 RC4 与 CryptoAPI 解密里每 1024 字节走一遍，改前是零分配的栈数组。实施时换过，复核时逐字恢复成改前的两段。

#### UTF-8

- 扫描器 `fn_entity` 里手写的码点转 UTF-8 四分支换成同模块的 `utf8_push`。
- `xml.cpp` 匿名命名空间里的 `fn_utf8_next` 提升为 `core::utf8_next`，与 `utf8_push`、`utf8_valid` 并列（导出面新增一个函数）；函数体原样搬动，调用方保证 `st_pos` 小于串长。xlsx 写出侧的 `fn_text_bad` 改用它，手写的解码循环删除，仍是「先 `utf8_valid` 再逐码点过 `xml_char_ok`」。`utf8_valid` 与 `encode_utf16_to` 没有动。
- 等价性用临时程序验证（不入库，与项目相同的编译器与标准库）：新旧 `fn_text_bad` 对长度 1 到 3 的全部 16843008 个输入与 80 万组随机串（合法码点编码后随机插入字节与拼接）输出全部相同，其中判非法 15988122 组；旧四分支与 `utf8_push` 对全部 1112033 个 XML `Char` 码点输出字节相同，同时核对了 `utf8_next` 解回同一码点并停在串尾。

#### 重复段合并

| 位置 | 改前 | 改后 |
|---|---|---|
| `src/xls/reader_sheet.cpp`，SHAREDFMLA 与 ARRAY | `fn_sheet_on_sharedfmla` 与 `fn_sheet_on_array` 两个函数整体同构，只差头长度、长度字段位置与 `b_shift` | `fn_sheet_on_shareddef(sh, sp, st_head, st_cce_off, b_shift)`，switch 的两个分支各调用一次 |
| 同文件，FORMULA、SHAREDFMLA、ARRAY 的 rgce 取段 | 三处各写一遍「记录体够长就零拷贝切出 rgce 与尾段，不够就跨 CONTINUE 拼接」 | `fn_rgce_segment(…, st_head, u4_count, vec_store)`：够长时返回指向记录体的视图，不分配、不拷贝；不够时字节收进调用方给的 `vec_store`，返回指向它的视图。`SpliceRgce` 与 `fn_splice_rgce` 删除。跨 CONTINUE 拼接成功后三个调用方都把游标推进到拼接之后（`sh.cur.st_pos = o_seg->st_next`），与改前一致；第一版实现里 SHAREDFMLA 与 ARRAY 的合并函数漏了这一句，输出相同但被消费的 CONTINUE 记录会被再访问一遍，复核时补回 |
| 同文件，LABEL 与 STRING 取串 | `fn_sheet_label_text` 与 `fn_sheet_string_text` 整体同构，只差起始偏移（8/9 对 2/3） | `fn_sheet_cell_text(sh, sp, st_cch_off, st_off, cell)`；两个热分支体里仍是一次调用，没有再嵌一层，九个热分支保持就地展开 |
| `src/formula/decode.cpp`，字符串 token 与内联函数名 | 两处各写一遍「标志位为 1 取两倍字节交 `u16_units_to_utf8`，否则逐字节 `latin1_push`」 | `fn_read_token_str(rd, cch, flags)`；`fn_run` 主循环与两个 switch 的结构不变，压栈函数的调用层数不变 |

库内 27 个实现单元合计 11238 → 10956 行；`xls.cppm` 170 → 131，`core.cppm` 502 → 522，`xlsx.cppm` 231 → 236（非导出段多了三条声明）。其余同构（引用与区域的读函数、主流与附加流的助手、优先级爬升的层函数、定长短串的读取、BOF 检查、大小写折叠、UTF-16 转 UTF-8、两张错误码文本表）没有动，留给最终的两轴审查验收。

#### 纯别名的处理

只清「函数体只有一条 `return g(…)`、实参与形参一一对应」的别名：`fn_fail`（`core::fail` 的别名，45 处调用）在调用点直接写 `core::fail`，声明与定义删除；`fn_u2`、`fn_u4`（`core::u2_at`、`core::u4_at` 的别名，15 处）同上；五个 AES/RC4 转发包装随句柄改造删除。带固定错误码或固定消息的包装（`fn_fail_msg`、`fn_zip_fail`、`fn_value_bad`）与 `core` 的公开访问器保留，它们是接口；`(wb, 密码)` 形态的两个写出重载是一行转发，为保住「显式空密码报错」的语义保留。逐个处置见报告附录。

#### 越界索引与空 `PartName`：先红后绿

- 新增用例 `xls_worksheet_bad_idx`：对一张表的工作簿用恰好越界、再大一与远越界三个索引，断言错误码是 `kInvalid` 且消息不变，界内索引照常解析。改前三个编排都失败，输出 `xls worksheet index 1 accepted code unable to parse file`（另两个索引各同样一行）；`parse_worksheet` 的越界分支由 `kParse` 改为 `kInvalid` 后通过。xlsx 的 `case_xlsx_worksheet_bad_idx` 不动；既有用例没有断言旧错误码的，没有需要调整的既有断言。
- 新增用例 `xlsx_empty_part_name`：`make_xlsx` 的包在 `[Content_Types].xml` 里插入两条 `PartName=""` 的 `Override`（内容类型分别是共享字符串与工作表），断言完整管线与顺序流式都照常打开并读出单元格。改前基线编排失败：共享字符串那条被登记进内容类型表，按类型找到的部件名是空串，两条读路径的打开都报 `xlsx: part not found: `，退出码 1。消毒器编排下的现象：硬化编排对空串调用 `front()` 触发 libc++ 受检断言中止（SIGILL，退出码 132，没有任何输出）；ASan 编排与基线编排相同，退出码 1，没有消毒器报告——空串的 `front()` 读的是短串缓冲区内的字节，ASan 看不出来。条件改成「`PartName` 存在且非空」后通过。

#### 其余补测

- `xlsx_percent_part`：六张表的关系目标与 `PartName` 分别用大小写混合的 `%XX`（`%73heet%31`、`%5F`、`%7e`）、非法转义 `%GG`、串尾不完整的 `%` 与 `%7` 写出，两条读路径都归一化到实际部件并读出各自的值。
- `xlsx_err_table`：八个错误串在完整管线与顺序流式两条读路径上读回的错误码；写侧在产物的工作表部件里逐个断言错误串文本；写出后两条路径读回。
- 变异检验（临时改动，只留数据）：同时让百分号解码失效、把错误码表的 `#NUM!` 改指 `kNA`、把两组 `operator&` 改成按位或，`xlsx_percent_part`、`xlsx_err_table`、`xlsx_read_semantics`、`xlsx_fonts` 四个用例都转红。
- 新增用例四个，用例数 184 → 188，四个用例都登记在名表末尾。

#### 脚本去重

新增 `Script/dump_util.py`，顶层只有标准库（`csv`、`io`、`subprocess`），放三样东西：调用被测程序的样板（`run_program`、`run_dump`）、取自 `cross_check_xlrd.py` 的 CSV 解析（`csv.reader` 加事后反转义，带 `csv.field_size_limit`）与表头、合并区的解析（`split_sheets`、`sheet_lines`、`take_merges`、`parse_dump`）。

| 脚本 | 删掉的副本 | 改法 |
|---|---|---|
| `cross_check_xlrd.py` | `unescape`、`parse_row`、`sheet_lines`、`take_merges` 四个定义，`dump_lines` 里两处 `subprocess.run` 样板 | 四个函数改从共享模块导入（`check_synth.py` 经模块属性照常取到），样板换 `run_program`；`sheet_lines` 改为基于 `split_sheets` |
| `check_xlsx_openpyxl.py` | 手写状态机 `split_quoted`、整体解析 `parse_dump`、再去一层引号的 `unquote`，`run_dump` 的六行样板 | 用共享的 `parse_dump`（行解析换成 `csv.reader`）与 `run_dump`；`norm_cell` 不再去引号——转储与期望两侧对称，对拍结论不变，两端带真实引号的文本从此按原值比 |
| `check_xlsx_encrypted.py` | `run_dump` 的六行样板 | 共享 `run_dump`，三元组的返回形态留在三行的 `run_out` |
| `check_encrypted.py` | `run_dump` 里的 `subprocess.run` 样板，重复的 `import olefile` | 样板换 `run_program`；模块文档串与其余注释不动 |
| `check_synth.py`、`check_write_xlrd.py` | 各一份 `importlib` 动态加载样板，以及只给它用的 `ROOT` | 普通 `import cross_check_xlrd as CROSS` |

- 对拍：改前七个脚本的 stdout、stderr 与退出码先存档（会往被测程序所在目录写产物的两个脚本用临时目录里的程序副本跑）；改后各跑两遍（配改前的程序、配改后的程序），七个脚本的 stdout、stderr 与退出码逐字节相同。
- 三方库缺失的跳过行为另做对拍：用 `PYTHONPATH` 指向抛 `ImportError` 的假库，六种缺失组合（全缺、只缺 xlrd、只缺 openpyxl、只缺 msoffcrypto、只缺 olefile、不缺）乘七个脚本共 42 组，改前（`git archive HEAD` 导出）与改后的输出和退出码全部相同。共享模块没有连带要求任何三方库。
- 三个脚本里直接用 `subprocess.run` 调示例程序的内联调用没有收进共享模块，它们不在票面点名的范围内。

#### 等价性验证

改前在基线编排保存可执行文件，改后比对 34 项：31 项逐字节相同；`xls_unit --list` 是改前的 184 行加新增的四行（在末尾），`xls_unit --all` 的汇总由 `cases 184 failed 0` 变成 `cases 188 failed 0`，这两项是新增用例的必然结果；`xls_bench_save` 只差三行耗时数字，产物字节数相同。加密的已知答案向量与回环用例原样通过。ASan 与硬化编排没有保存改前的可执行文件，这两个编排以 ctest 全量验证。

#### 性能对比

绑定性能核，改前程序的两份标签（A、C）与改后程序（B）三方交错、按拉丁方轮换先后，共 36 轮：任务书要求的 24 轮跑完后有五格的中位数差超过判据，为分辨它们追加 12 轮。本票触动热路径的地方有四处：LABEL 与 STRING 的取串（`fn_sheet_cell_text` 多两个偏移实参）、rgce 取段、xlsx 写出的文本门、KDF 迭代体里的 `hash_final`。没有增删任何数据成员，`SeqStream::vec_part` 保留。单峰格按中位数比，多峰格只看最小值与更大语料的同路径格子；收尾的格式修正之后重新构建，基准程序的 976 个函数与跑过基准的那一份逐指令相同、地址相同，下面的读数对最终提交有效。

**机器码对照。** 规范化地址之后，基准程序里 976 个函数中 876 个逐指令相同。指令数变化的只有本票改到的地方：`parse_worksheet` 858 → 868 条、76 → 75 次调用（取串调用多传两个立即数，rgce 取段由三份内联的骨架变成对 `fn_rgce_segment` 的调用），`fn_entity` 248 → 218 条，`hash_final` 115 → 37 条，`fn_run` 2989 → 2865 条、219 → 205 次调用（两份读串循环内联成一份）。`xml_next`、`fn_scan_*`、`fn_text_valid`、`fn_store`、`fn_reset`、`rec_next`、`seq_cell_next`、`fn_walk_sheet`、`fn_read_text`、`fn_spin_hash`、`ole::open_owned`、`ole::read_stream` 逐指令相同。地址上，`core` 的代码量变了，各函数随之移动：`xml_next` 由 0x140027dd0 前移到 0x140027250（相对 64 字节边界的位置不变），`xls::parse_worksheet` 与 `ole::open_owned` 各后移 32 字节。

**单峰格**没有回退。三个数依次是改前、改后、改前的第二份标签，单位毫秒：

| 格 | 最小值 | 中位数 | 均值 | 中位数差 B/A、B/C |
|---|---|---|---|---|
| KDF | 24.4 / 20.9 / 24.1 | 25.6 / 22.15 / 25.6 | 25.78 / 22.32 / 25.86 | −13.5%、−13.5% |
| xlsx dense L 的 seq | 84.2 / 83.8 / 84.1 | 88.15 / 88.4 / 87.9 | 88.31 / 88.82 / 88.23 | +0.3%、+0.6% |
| xlsx dense L 的工作表解析 | 142.4 / 140.7 / 140.9 | 146.95 / 147.45 / 146.85 | 147.73 / 147.55 / 147.11 | +0.3%、+0.4% |
| xlsx dense L 的纯步进 | 50.5 / 52.6 / 51.5 | 54.2 / 55.3 / 54.3 | 54.36 / 55.24 / 54.49 | +2.0%、+1.8% |
| xlsx sst L 的 open | 72.9 / 73.1 / 75.3 | 79.85 / 80 / 79.75 | 80.14 / 80.44 / 79.90 | +0.2%、+0.3% |
| xlsx sst L 的 seq | 222.7 / 225.6 / 218.9 | 234 / 234.45 / 232.3 | 234.26 / 235.29 / 231.80 | +0.2%、+0.9% |
| xlsx sst L 的工作表解析 | 227.5 / 232.5 / 226.9 | 240.75 / 242.55 / 239.85 | 241.78 / 243.31 / 240.25 | +0.7%、+1.1% |
| xlsx rich L 的 open | 65.6 / 68.4 / 66.3 | 69.85 / 70.75 / 69.75 | 69.71 / 71.01 / 69.94 | +1.3%、+1.4% |
| xlsx rich L 的 seq | 75.7 / 77.2 / 75.3 | 79.55 / 79.9 / 78.6 | 79.90 / 80.25 / 79.61 | +0.4%、+1.7% |
| xlsx rich L 的工作表解析 | 12.2 / 12.6 / 12.1 | 13.3 / 13.5 / 13.2 | 13.33 / 13.57 / 13.22 | +1.5%、+2.3% |
| xlsx rich L 的纯步进 | 49.3 / 52.7 / 49.8 | 53.3 / 54.65 / 53.65 | 53.45 / 54.97 / 54.05 | +2.5%、+1.9% |
| xlsx sparse L 的工作表解析 | 9.7 / 9.7 / 9.6 | 10.55 / 10.5 / 10.45 | 10.49 / 10.65 / 10.47 | −0.5%、+0.5% |
| xls dense L 的工作表解析 | 19.9 / 19.2 / 17.6 | 20.85 / 20.95 / 20.8 | 20.99 / 20.94 / 20.67 | +0.5%、+0.7% |
| xls sst L 的工作表解析 | 29.1 / 30.5 / 30.5 | 32.3 / 32.3 / 32.75 | 32.07 / 32.40 / 32.83 | 0.0%、−1.4% |
| xls rich L 的工作表解析 | 0.8 / 0.8 / 0.8 | 0.9 / 0.9 / 0.9 | 0.87 / 0.90 / 0.87 | 0.0%、0.0% |
| xls sparse L 的工作表解析 | 0.7 / 0.7 / 0.7 | 0.8 / 0.8 / 0.8 | 0.80 / 0.79 / 0.78 | 0.0%、0.0% |
| xlsx M 档各格（dense、sst、rich、sparse 的工作表解析与 seq、纯步进） | — | — | — | 持平到 +3.6%（rich M 的工作表解析） |

- KDF 段改后快 13.5% 与 13.5%：改后 36 轮的最大值 25.3 低于两份改前的中位数 25.6，两组读数不重叠。迭代体的两次更新、一次取摘要没有变，省掉的是 `hash_final` 里 Botan `secure_vector` 的一次构造与一次逐字节拷贝。
- **24 轮时触到判据的五格。** 其一是 `xls rich L` 的容器解包（OLE 解包）：中位数 0.9 / 0.95 / 0.9（+5.6%、+5.6%），均值 0.933 / 0.954 / 0.942。这一格的读数打印到 0.1 ms，逐轮只有 0.9 与 1.0 两个值（改后另有一轮 1.1），中位数跨过半个打印步长就是 5.6%。两个改前标签之间同样在跳：第一批 12 轮里 A 与 C 的均值都是 0.967、B 也是 0.967；第二批里 A 0.933、B 0.942、C 0.917——标签之间的起伏（5.4%）比改后对它们的差（1.3% 到 2.2%）还大。追加第三批 12 轮后，36 轮的最小值是 0.9 / 0.9 / 0.9，中位数 0.9 / 0.9 / 0.9，均值 0.931 / 0.950 / 0.939。这条路径上的 `ole::open_owned`、`ole::read_stream`、`xls::read_workbook_stream` 本票没有改动，机器码逐指令相同，只是整体前移 32 字节；同一段代码在 dense L 与 sst L 的容器解包上三个标签的中位数相同。判断为打印精度下的量化抖动，不是回退。
- 其二是 `xlsx rich M` 的工作表解析：24 轮的中位数 1.45 / 1.5 / 1.35（+7.1%、+11.1%），逐轮读数在 1.2 到 1.7 之间散布，标准差约为中位数的 10%；第一批 12 轮改后的均值 1.425 低于改前 A 的 1.467，第二批 1.483 高于 A 的 1.342，方向不一致。36 轮的中位数 1.4 / 1.45 / 1.4（+3.6%、+3.6%），均值 1.39 / 1.43 / 1.42；更大语料的同路径格子 `xlsx rich L` 的工作表解析 +1.5%、+2.3%，这条路径上的 `fn_walk_sheet` 与 `fn_read_text` 逐指令相同。其余三格在 S 档，见下一条。
- **打印精度不足的格子。** S 档有三格的中位数差超过 5%：`xlsx rich S` 的工作表解析 0.1 / 0.2 / 0.1（+100%、+100%），`rich S` 的纯步进 0.7 / 0.8 / 0.7（+14.3%、+14.3%），`sst S` 的容器解包 0.3 / 0.4 / 0.3（+33.3%、+33.3%；24 轮时两份改前之间也差 16.7%）。它们的读数在 0.1 到 0.8 ms 之间，逐轮只在相邻两个打印值之间跳，中位数差一个打印步长就是 14% 到 100%；均值差依次是 +29% 与 +19%、+2.6% 与 +3.4%、+4.9% 与 +7.4%。更大语料的同路径格子持平：rich M 的工作表解析 +3.6%、+3.6%，rich L +1.5%、+2.3%；rich L 的纯步进 +2.5%、+1.9%；sst L 的容器解包 0.0%、+0.7%。

**多峰格**（四个已知的多峰格）的最小值三个标签大体一致，更大语料的同路径格子持平，不单独判定：

| 格 | 最小值 | 中位数 | 中位数差 B/A、B/C | 更大语料的同路径格子 |
|---|---|---|---|---|
| xls dense M 的工作表解析 | 2.5 / 2.5 / 3.2 | 4.35 / 4.4 / 4.4 | +1.1%、0.0% | dense L +0.5%、+0.7% |
| xls sst M 的工作表解析 | 1.7 / 1.7 / 1.7 | 1.9 / 2.1 / 1.95 | +10.5%、+7.7% | sst L 0.0%、−1.4% |
| xls sst L 的 open | 19.9 / 19.8 / 19.3 | 22.5 / 23.35 / 21.8 | +3.8%、+7.1% | — |
| xls sst M 的 open | 1.9 / 1.9 / 2.0 | 2.5 / 2.3 / 2.65 | −8.0%、−13.2% | — |

落峰情况同票 34、票 35 的记录：这四格的逐轮读数在快慢两簇之间跳（`xls sst L` 的 open 在 19.9 与 28.1 之间），中位数随落峰比例左右，三个标签的方向不一致。

#### 构建

三编排增量构建零告警，ctest 180/180 全绿 ×3（基线 13.14s / ASan 53.29s / 硬化 13.66s），无消毒器输出；最终形态的基线编排另做一次清空重编，129 步零告警，180/180 全绿（13.88s）。

### 单元测试重组（issue #37）

阶段④的最后一张。`Test/unit.cpp` 12615 行（188 个用例、58 个助手函数、18 个常量、10 个结构体、51 条 `using` 声明）按被测模块拆成 16 个翻译单元加两个头；用例注册表由字符串数组加 188 支字符串比较链改成函数封装器表；CTest 的逐例清单不再手写，改由脚本在配置阶段从注册表生成。用例数 188 不变，运行器行为不变，以改前改后同一组输入的输出逐字节比对代替红灯。

#### 改前的事实

- 「手抄四份」是四处：`case_*` 函数名、`karr_cases` 的 188 个字符串、`run_case` 里 188 支 `if (str_case == "...")`、`CMakeLists.txt` 的 `foreach(CPPXLS_CASE IN ITEMS ...)`。
- CMake 那一份是 171 条对 188 例。缺的 17 条是 `biff5_ptgstr_codepage`、`biff5_ref_tokens`、`crypt_idempotent`、`formula_array_const`、`formula_attr_choose`、`formula_continue_rgce`、`formula_nonfinite`、`formula_ptg_space`、`formula_roundtrip_gaps`、`row_reserved3_flag`、`sheet_name_bad_chars`、`shrfmla_member_shift`、`string_continue`、`write_merge_overlap`、`xls_sst_mixed_ascii`、`xlsx_unsorted_grid`、`xml_scan_gates`，只靠 `unit_all` 兜底。

#### 落脚点

用例按它直接调用的模块归组，文件名跟着库的实现单元走；助手跟着用例走，被两个以上文件用到的进共享层。

| 文件 | 用例 | 行数 | 内容 |
|---|---|---|---|
| `unit.cpp` | — | 266 | 注册表 `karr_cases`、`CaseEntry`、`fn_case_find`、`main` |
| `unit_cases.hpp` | 188 | 209 | 全部用例的原型，按文件分组 |
| `unit_common.hpp` / `.cpp` | — | 50 / 414 | 两个以上文件共用的助手 |
| `case_core.cpp` | 2 | 188 | `utf8_valid`、`fs_atomic_write` |
| `case_crypt.cpp` | 8 | 648 | xls 加密（RC4、XOR、FILEPASS 记录） |
| `case_xml.cpp` | 4 | 649 | XML 扫描器门用例、XML 1.0 符合性、放行面、嵌套深度上限 |
| `case_ole.cpp` | 4 | 106 | 直接调 `cppxls::ole::` 的四个 |
| `case_formula.cpp` | 30 | 1652 | 公式编解码与公式单元格读取 |
| `case_xls_read.cpp` | 36 | 1594 | 全局与工作表记录、单元格、合并区、快速模式、维度 |
| `case_xls_string.cpp` | 16 | 1427 | SST、跨 CONTINUE 取串、码页 |
| `case_xls_write.cpp` | 27 | 1685 | BIFF 写出与校验门 |
| `case_xlsx_read.cpp` | 31 | 1782 | 完整管线读取与三个打开入口 |
| `case_xlsx_seq.cpp` | 7 | 400 | 顺序流式 |
| `case_xlsx_write.cpp` | 9 | 840 | xlsx 写出 |
| `case_xlsx_crypt.cpp` | 9 | 202 | ECMA-376 Agile 与 Standard 加密 |
| `case_xlsx_zip.cpp` | 4 | 81 | zip 容器 |
| `case_corpus.cpp` | 1 | 364 | 基准语料 S、M 两档双格式对拍 |

- 18 个文件共 12557 行。全部用例函数从匿名命名空间提到 `namespace cppxls::test::unit`（外部链接），各文件私有的助手留在该文件嵌套的匿名命名空间里。原文件顶部 51 条 `using cppxls::test::…` 声明随之删除：代码进了 `cppxls::test::unit`，夹具与语料模块的名字从外层命名空间 `cppxls::test` 直接可见，不再需要逐条引入。
- 共享层对外声明 13 项：常量 `kStPad` 与 12 个函数 `globals_then`、`open_wb`、`sheet_cell`、`open_wb_mode`、`worksheets_equal`、`write_ok`、`open_xlsx_wb`、`fn_xl_hex`、`t_hex`、`t_agile_ole`、`t_std_ole`、`fn_scan_trace_esc`，全部在 `inline namespace detail` 里——它们是跨文件共用的内部助手，`cpp26.md` 第六节给这种实体的位置是匿名命名空间或 `inline namespace detail`；内联命名空间的成员在外层可以直接无限定访问，搬动的函数体因此一行没改。只被共享助手自己用到的 11 项留在 `unit_common.cpp` 的匿名命名空间里（`cells_equal` 与加密包夹具 `t_u32b`、`t_sha`、`t_ecb`、`t_cbc_enc`、`t_b64`、`t_pw16`、`t_spin` 和三个常量）。
- 各文件的 `import` 与 `#include` 按该文件实际引用的命名空间与名字生成：用到 `cppxls::<模块>::` 的导入对应模块，用到夹具或语料模块导出名的导入对应测试模块，只有用到 `Test/args.hpp`、`Test/xml_fixtures.hpp`、`Test/unit_common.hpp` 里名字的才包含对应头。探针逐个去掉一条再编译：没有缺失的导入，也没有多余的包含；有 18 条导入在去掉后仍能编译，那是因为 `unit_common.hpp` 已经替它导入，显式写出直接依赖更稳，保留。

#### 注册表

```cpp
struct CaseEntry {
  std::string_view str_name{};
  std::function<int()> fn_run{};
};
```

- `Test/unit.cpp` 里的 `const CaseEntry karr_cases[]`，一行一个用例：`{"label_oob", [] { return case_label_oob(); }},`。每行是一个无捕获的 lambda，源代码里没有任何函数指针；行序沿用改前 `karr_cases` 的顺序，`xls_unit --list` 的输出因此逐字节不变。名字 24 到 25 个字符的六行在 80 列里放不下，按 clang-format 的形态折成两行。`CaseEntry`、`karr_cases` 与 `fn_case_find` 只被这一个翻译单元使用，都在它的匿名命名空间里，头文件只放用例原型。
- `run_case` 的 573 行比较链换成 `fn_case_find`（16 行，按名字线性查找，与既有的 `sheet_cell` 同一写法）；`main` 的三种调用形态不变，逐例调用先查表再 `fn_run()`，查不到打印 `unknown case:` 并返回 2。
- 表不能是 `constexpr`：`std::function` 在这套工具链上不能常量构造，表是静态存储期的 `const` 数组，启动时初始化一次。
- 改动一处搬动的行：`t_agile_ole` 的定义带默认实参 `kst_secret_units = 32`，原型也带，同一作用域里重复指定默认实参是编译错误——定义处去掉，由原型提供。
- 用例名字现在出现在三处：函数定义、`unit_cases.hpp` 的原型、注册表的行。三处之间全部由工具链机械核对：原型与定义由脚本核对，注册表的行与定义由脚本核对，行里的调用与原型由注册表所在翻译单元的编译核对。issue #43 另有「手抄多处的用例名集中定义」一项。

#### CTest 清单的生成与校验

- `CMakeLists.txt` 顶部以 `file(GLOB ... CONFIGURE_DEPENDS)` 收集 `Test/case_*.cpp`，结果同时喂给 `add_executable(xls_unit)` 与 `CMAKE_CONFIGURE_DEPENDS`；新增用例文件不必改构建脚本。
- `Script/gen_unit_cases.py`：读 `Test/unit.cpp` 的注册表、`Test/unit_cases.hpp` 的原型与 `Test/case_*.cpp` 的用例定义，输出用例名每行一个。`CMakeLists.txt` 在配置阶段 `execute_process` 调它，逐个 `add_test`；脚本以非零退出码结束时配置 `FATAL_ERROR`。
- 脚本拒绝的形态：表内重名；行内用例名与它调用的函数名不符（`{"a", [] { return case_b(); }}`）；`Test/case_*.cpp` 里有定义而注册表里没有行；注册表里有行而没有定义；原型没有定义；定义没有原型；表内无法识别的行（一行既不是合法的注册表行也不是空行，包括缺尾逗号的行）；表没有闭合；文件里找不到表或找到多于一张；空表。最后四条是结构检查：解析器不能悄悄漏读一行。
- 演练（基线编排，改动后恢复并核对文件字节）：七类脱节逐一注入，配置都以指名道姓的消息失败；完整地加一个用例（定义、原型、注册表行）后不手动配置、直接 `ninja`，CMake 自动重新配置，ctest 条目 199 条、新用例在列且可运行；另建一个新文件 `Test/case_drill.cpp` 同样只跑 `ninja`，glob 重新收集、文件被编译、条目 199 条；两种情形恢复后都回到 198 条。
- 逐例条目与 `unit_registry` 自此依赖 Python（七条交叉对拍本就如此）。未找到 Python 时配置照常通过并打一条告警，只登记 `unit_all` 与 `fuzz_xml_truncate`；改前没有 Python 时有 171 条逐例条目。票面的「由脚本生成」含着这层依赖，但票面没有明说，记在这里。

#### 测试缝与注册表脚本的契约

`/implement` 经 `/tdd` 要求先定测试缝、向用户确认；确认没有得到回答，按推荐的方案做：缝一是 `xls_unit` 命令行，以改前改后的等价性比对代替；缝二是注册表脚本的契约，新增 ctest 条目 `unit_registry`（`Script/check_unit_cases.py`）——这一条不在票面里，规格轴复核的判断是对验收项「一一对应」的支撑而非蔓延。

- 脚本的契约按七刀红绿写成：合法注册表按行序给出用例名；重名拒绝；行内名字与函数名不符拒绝；定义未登记与登记无定义拒绝；无法识别的行、找不到表、空表拒绝；真实源码树里脚本读出的名单与 `xls_unit --list` 逐行一致；原型与定义互相核对。行形态从 `unit::case_x` 改成不带限定的 `case_x`、两行形态、以及原型核对，都是先改检查看红、再改实现转绿的。
- `unit_registry` 的断言：脚本读出的名单与 `xls_unit --list` 逐行一致（含顺序）；表内空行与 CRLF 行尾不影响解析；出现两张表拒绝；十二类畸形注册表各自被拒，并且拒绝的理由必须对得上——`rejects` 断言报错信息里含对应的完整短语。
- 变异检验（临时改坏生成脚本，恢复后核对字节）三轮。第一轮九个变异体里两个幸存——拆掉重名检查、拆掉「无法识别的行」检查后测试仍然绿，原因是那两个样本同时触发了别的防线（被「定义未登记」顺带拦下），测试只断言了「报错」而没有断言「为什么报错」；改成每个样本只触发一道防线并断言理由之后全部被杀。加上原型核对之后的第二轮又有两个幸存：一个是真漏洞——「登记无定义」的理由断言用的是子串 `undefined`，被 `declared but undefined` 蒙混过关，改成完整短语；另一个是假象——检验工具刚写完变异体就起子进程，仓库在网络盘（SMB 共享）上，子进程读到的是上一个变异体的内容，检验工具改为写完后清掉字节码缓存、等到新进程读回的字节与写入一致再跑。最终十二个变异体全部被杀。

#### 文本级搬动的核对

拆分由脚本做（临时工具，不入库）：按顶层块切分旧文件，逐块决定去向，新增的行只有文件头的导入与包含、命名空间括号、原型、注册表行。核对（改前的 `unit.cpp` 对 18 个新文件）：

- 旧文件保留的 11542 行非空行在新文件里一行不少（按多重集比对）；删除的 767 行非空行是 51 条 `using` 与 `karr_cases`（121 行）、`run_case`（573 行）、`main`（27 行）三个块。
- 新增的非空行 609 条：文件头导入与包含 91、命名空间括号 64、用例原型 188、注册表 195（188 行加六个折行与表头一行）、其余 71 条是 `CaseEntry`、`fn_case_find`、`main` 的新行、共享助手的原型与两处 `inline namespace detail`。新增行没有一行超过 80 列；搬动行里超过 80 列的 49 行是存量（改前 50 行）。
- 生成器出过三处错，都在提交之前被编译或核对拦下、随即修正：给 `CaseEntry` 开的 `namespace cppxls::test` 没有闭合；`constexpr` 常量 `kStPad` 同时进了头与 `.cpp`（会重复定义）；限定名的嵌套命名空间定义写在自己的父命名空间里面——本机 Clang 23 把 `namespace cppxls::test::unit {` 的首段解析成相对父命名空间的名字，凭空造出 `cppxls::test::cppxls`，此后这个翻译单元里 `cppxls::test` 内部对 `cppxls` 的查找全被它劫持。修法是两层都写在最外层，与各接口单元的写法一致。

#### 两轴复核的处置

标准轴报两条硬违规（同一个根）与两条判断题；规格轴报无缺失、三条未要求的行为与一处缺口。

- **共用助手的链接性**（硬违规，`cpp26.md` 第六节）：已改，见「落脚点」第二条。
- **用例文件清单三处**（判断题，疑似 Duplicated Code / Shotgun Surgery）：已改，`CMakeLists.txt` 里手抄的 14 行源文件清单删除，glob 上移并带 `CONFIGURE_DEPENDS`。生成脚本里另有一个同样形态的 glob——它独立于 CMake 运行，`unit_registry` 直接调它。
- **`unit_registry` 没有设 `PYTHONIOENCODING`**（与七条对拍条目不一致）：已补。
- **孤儿原型能通过配置**（规格轴实测）：已改，脚本核对原型与定义两个方向。
- **逐例条目依赖 Python**：未要求的行为，已记录，见上。
- **新增两个首方头文件**（硬违规）：未在本票消除，提请裁定。`cpp26.md` 第二节写「自有代码优先命名模块」，`.hpp` 的许可只给旧存量、过渡期渐退。正形态是做成测试模块 `cppxls.test.unit`：接口单元导出 `CaseEntry`、非导出段放原型与共用声明，16 个翻译单元改成模块实现单元。没有在本票做的原因有二。其一，`case_xml.cpp` 所含的 `xml_fixtures.hpp` 与 `unit.cpp` 所含的 `args.hpp` 自带 `import`，进模块单元只能落在全局模块片段，而 `cpp26.md` 一·六的注记写明这只是一名编译器的宽容、「一律不这么写」——要干净就得把这两个夹具头并进测试模块，连带改动 `cppxls.test.fixture` 的导出面与 `fuzz_xml_truncate` 等用头文件的非模块翻译单元，是另一张票的量。其二，ADR-0006 把「不留首方 `.hpp`」划在 `src` 为界，测试侧现有的 `args.hpp`、`xml_fixtures.hpp` 就是这个边界下留下的，本票的两个头与它们同一类（只放声明，实现在 `.cpp`）。这是与 `cpp26.md` 的出入，不是与 ADR 的矛盾——ADR-0006 的决定不受影响、未改。测试侧是否整体迁模块、何时迁，请裁定。

#### 等价性验证

改前三编排的可执行文件留存于仓库之外，三个编排各自比对。

- `xls_unit --list` 与 `--all` 的输出逐字节相同（188 行名单、`cases 188 failed 0`）。
- 188 个用例逐个用改前与改后的程序各跑一遍（每次在干净的临时目录里）：标准输出、标准错误、退出码、遗留的临时文件四项全部相同，三编排均如此。运行器的六种调用形态（无参、`--list`、`--all`、不存在的用例名、错误开关、两个实参）输出与退出码相同。
- 其余七个可执行文件的源码没有动，清空重编之后与改前各差 6 个字节，分两处，都是链接时间戳（PE 头与调试目录各一个字段），代码逐字节相同。
- 编译耗时（同一组旗标，`-c`，两次取小）：改前的单文件 11.95 秒；改后 16 个翻译单元最慢的 `case_xls_write.cpp` 2.01 秒，串行合计 20.44 秒。改一个用例文件只重编它自己再链接。

#### 构建

三编排各做一次清空重编（基线 162 步、ASan 160 步、硬化 160 步），零告警；ctest 198/198 全绿 ×3（基线 13.52s / ASan 60.27s / 硬化 14.00s），无消毒器输出。ctest 条目 180 → 198：188 条逐例、新增的 `unit_registry`、原有的 `unit_all`、`fuzz_xml_truncate` 与七条交叉对拍。

#### 范围外发现与未尽事项

- 注册表的行序是改前 `karr_cases` 的历史顺序，不是按模块分组。换成按模块分组只需改 `Test/unit.cpp` 一处，`--list` 与 ctest 的顺序随之改变。
- 仓库在网络盘上。任一 `CMAKE_CONFIGURE_DEPENDS` 文件改动后跑 `ninja`，CMake 会重新配置两轮才稳定（`ninja -d explain`：重新生成的 `build.ninja` 时间戳比触发文件早几十毫秒）；对 `CMakeLists.txt` 本身做同样的实验也是两轮，与本票的接线无关。同理，刚写入的文件新进程未必立刻读到，上面的变异检验因此加了读回核对。
- 存量的超长行与测试侧的命名风格留给 issue #43。

### core 与 ole 存量风格（issue #39）

阶段⑤的第一张。`src/core` 与 `src/ole` 两个模块的存量变量名按 `ARCHITECTURE.md`「命名前缀扩展」的前缀表与缩写表改名，命名空间作用域的具名常量统一为 `kCamelCase`，`const` 局部去掉 `k`，类类型变量补花括号初始化。行为不变，以改前改后的等价性比对与函数级反汇编对比代替红灯。

#### 改前的事实

- 临时工具（不入库）先做 AST 枚举并与 clangd 交叉核对：全仓 5872 个声明里 5867 个两引擎的 token 集合一致，其余 5 个是 clangd 多找到一个 token，clangd 报错 0。分诊结果：两个模块 1166 处声明里 338 处要改名——`const` 局部带 `k` 130、前缀写错 25（`i_`、`int4_`、`chr_`、`o_`、`fp_`）、没有前缀 45、只有缩写没有助记符 138（`wb`、`cur`、`cell`、`ob` 这类）；另有模板参数类型 `T` 的两处 `t_v`，前缀表没有规则，未动。
- 命名空间作用域的具名常量 54 个，44 个不是 `kCamelCase`（含 `ku4End` 这种类型段小写的 5 个与 `kiXmlDepthMax`）。
- 数据成员 139 个，10 个不符合前缀表。
- 类类型变量没有初始化式的：局部 39 处、成员 33 处（成员全是 `std::vector`、`std::string`、`std::optional`）。

#### 做法

- 工具的对照表由脚本从 `ARCHITECTURE.md` 的缩写表生成（95 个缩写），后面四张改名票沿用。先做接口单元 `core.cppm`：它的形参在 6 个实现单元里的 36 处配对声明随同一次落盘改掉，共 77 处声明、178 个 token；之后改实现单元不再触及接口单元，全量重编只发生一次。
- 人工起名的约定：只读访问的单个对象参数用「缩写_source」，被写入的用「缩写_target」，出参用「缩写_out」；扫描器里「游标之后尚未消费的输入」的局部视图与游标的同名成员统一叫 `str_rest`。XML 扫描器的游标参数一律 `cur_scan`——按用途命名，不按可变性。初版用 `cur_target` / `cur_source` 区分可变与只读，两轴复核指出 `fn_decl_quote` 推进游标却叫 `source`、`fn_parse_agile` 的游标是输入却叫 `target`，遂统一。工具给的候选多是函数名拆开拼在缩写后面（`xml_attr` 的游标参数被建议叫 `cur_attr`），没有采用。
- 机械建议被改取的 47 处。一类读起来不成话：`dig_kd` → `dig_md5`、`key_key` → `key_block`、`crun_run` → `crun_cipher`、`crypt_info` → `crypt_source`、`aplan_plan` → `aplan_out`。另一类是去掉 `k` 后与同函数既有名字冲突的两处：`ksp_salt` → `sp_salt` 撞形参 `sp_salt`，改 `sp_salt16`；`kst_name` → `st_name` 撞出参 `st_name`，改 `st_name_start`。冲突由工具的干跑拦下，没有落盘。
- 具名常量 44 个改成 `kCamelCase`（`ku2_rec_file_pass` → `kU2RecFilePass`、`kSt_block` → `kStBlock`）。AST 索引漏掉三类引用，脚本按「文件内常量只在定义文件里补、导出常量全仓补」补齐后才落盘：作模板实参的 `std::array<std::uint8_t, kst_block>`，以及导出常量 `kiXmlDepthMax` 在本模块与 `src/xlsx/reader_common.cpp` 的引用。两处同名异值随改名分开：`kStBlock` 在 `crypt.cpp` 是 RC4 的块长 1024、在 `ooxml_crypt.cpp` 是 AES 的块长 16，分别改 `kStRc4Block` 与 `kStAesBlock`；`cfb.cpp` 的 CFB 标记常量与 `ole.cpp` 同值不同名（`kU4End` 对 `kU4EndOfChain`），统一成 `ole.cpp` 那一套助记符，两份定义仍在。
- 数据成员 10 个用 clangd 改名（打开全部 62 个源文件）：`Error::u1_code` → `e_code`（107 处、18 个文件）、`XmlCursor::i_depth` / `i_depth_event` → `i4_depth` / `i4_depth_event`、`OutBytes::vec` → `vec_bytes`、`XmlCursor::sp` → `str_rest`、`HashDigest::arr` 与 `Rc4Key::arr` → `arr_bytes`、三个句柄结构体的 `up` → `up_engine`，共 220 个 token。clangd 漏掉经函数返回值再取成员的 6 处（`res.error().u1_code`），由构建报错指出后补齐。对导出实体改名，clangd 的事后诊断没有意义：各翻译单元读到的仍是磁盘上的旧模块文件，新名字要重建之后才可见，检查以构建为准。
- 花括号初始化 72 处。涉及的项目类型里没有默认初值的成员只有 `std::string` 与 `std::vector`，两种写法都是默认构造，状态相同；标准库类型（`std::vector`、`std::string`、`std::optional`、`std::error_code`、`std::random_device`）有用户提供的默认构造函数，两种写法等价。仍用圆括号带参构造的 10 处 `std::vector` 不在此列：改花括号会选中初始化列表构造函数，语义不同。
- 名字变长后挤出 80 列的 109 行折回 80 列以内。手工折行的第一版有 12 条语句首行缩进数错两格、若干续行没有对齐到左括号，另有一处把 `reinterpret_cast<std::uint8_t*>` 误写成带 `const` 的版本（构建报错拦下）。收尾改为以 clang-format 的输出作规范形态：仓库没有 `.clang-format`，实测最接近的配置（LLVM 为底，缩进 2、指针与引用左对齐、`case` 缩进、不补命名空间注释）仍与仓库有两处出入——函数签名里 `->` 的换行位置、个别调用的折行——所以只在四个条件同时成立时采纳：差异块落在本票改动过的行内、去掉空白后 token 相同、没有超过 80 列、不含 `->` 的换行。共采纳 104 块，折过的语句与改名后首行长度变化的多行语句一并归位。折行语句另与折之前去掉全部空白比对，除上述 `const` 一处外全部相同。

#### 两轴复核的处置

标准轴报两条硬违规、两条字面可判与若干判断题；规格轴报两处缺失、一处字面未满足与四处做错。两个子代理各带全新上下文，只读。

- **缩进**（硬违规，`cpp26.md` 二·格式「统一 2 空格」）：已改，见「做法」末条。
- **文档失实**（硬违规）：README 已写本票的小节而本文件未加，已补（即本节）；`ARCHITECTURE.md` 的差异提示里「已按本小节改完」说得过头（枚举值的切换留给 issue #44），举的例子里 `chr_`、`ctx`、`plan` 在全仓已不存在，已更正。
- **数据成员改名算不算票面说的「存量变量名」**（规格轴的判断）：在票内——写法约定写明「成员变量同样带类型前缀」，issue #38 的差异提示也点名了 `XmlCursor::sp` 与 `OutBytes::vec`。core 与 ole 之外的 21 个文件全是被改名的导出成员与常量的引用点，规格轴逐文件比对 token 后判为必要更新、无范围蔓延。
- **可变游标叫 `cur_source`**（两轴都指出）：已改为 `cur_scan`。
- **`kStBlock` 同名异值**（两轴都指出）：已分开。
- **不达意的名字**（标准轴，判断题）：已改 6 处——`ob_bytes` → `ob_fat`（改前叫 `fat_bytes`，装的是 FAT 镜像）、`layout_cfb` → `layout_image`、`fn_spin_hash` 里的 `dig_out` → `dig_buf`（同角色在别处叫 `dig_buf`）、`up_cipher` → `up_engine`（与 `HashCtx` 的成员同角色同叫法）、`fn_char_step` 的 `str_text` → `str_source`（与成员 `XmlCursor::str_text` 同名异义）。未改、记录：`_source` / `_target` 只表达可变性，扫描器的游标已另按用途命名，其余对象保留；`ole.cpp` 里「目录项」有 `p_entry`、`sp_ent`、`oentry_dir` 三个叫法，前两个是存量合规名。
- **验收「类类型变量均用花括号初始化」字面未满足**（规格轴）：10 处 `std::vector` 的圆括号带参构造保留，理由见「做法」。这是与票面字面的一处出入，提请裁定。
- **改动前就超过 80 列的行**（两轴）：本票没有触碰的照旧；触碰到的行里能按规范形态折回的已折，改动过的 35 个代码文件里超过 80 列的行由 57 行降到 39 行，剩余都是没有触碰的存量行。
- **README 质量基线的写法约定**（标准轴，本票触碰到的行上仍是旧写法）：`crypt.cpp` 两处两参 span 从 `data()` 构造；`text.cpp` 三处 C 数组作局部缓冲。属于 `-Wunsafe-buffer-usage` 基线（issue #23）的范围，未改，记入「范围外发现」。
- **常量仍用 `=` 初始化**（标准轴，判断题）：28 行命名空间作用域的 `constexpr` 标量常量保持 `=`，同模块另一些常量用 `{}`。票面只要求命名统一，未动。
- **模板参数 `T` 的两个 `t_v`**（两轴）：前缀表没有规则，未动，提请裁定。

#### 等价性验证

- 行为对拍（基线编排，改前的可执行文件留存于仓库之外）：34 项里 33 项逐字节相同——`xls_unit --all` 与 `--list`、示例程序的产物、带随机盐的加密产物交叉解密后的转储、25 份 CSV 转储、模糊扫描的输入数与切点数；不同的是 `bench_save`，输出带耗时数字。只在基线编排做了对拍，另两个编排靠 ctest 的 198 项（含七条交叉对拍）。
- 函数级反汇编对比（规范化地址与相对位移之后逐指令比）：七个可执行文件里指令级有差异的函数只有 4 个——`ole::open_owned`（843 → 846 条）、`core::xml_open`（136 → 136，栈布局变了）、`core::parse_file_pass`（258 → 270）、`core::xml_attr_pick3`（170 → 180），都是花括号初始化对没有用户提供构造函数的聚合「先清零、再默认构造」多出的代码，合计 +25 条指令，全是不在热路径上的每部件一次或每文件一次的函数；`make_file_pass_record` 有一条指令换了位置。基准程序 976 个函数里 972 个逐指令相同，单元测试程序 3035 个里 3030 个相同，点名的 22 个热路径函数（记录循环、XML 步进、顺序流式、inflate、KDF 等）没有一个不同。
- 分诊终态：两个模块 1166 处声明里 945 处合规，139 个数据成员全部合规，命名空间作用域的名字全部是 `kCamelCase`，待改的只剩 `T` 的两处。
- 干净度：新增行没有注释、没有非 ASCII 字节、没有行尾空白；工作区行尾与检出时一致，没有混合行尾。

#### 构建

三编排各做一次清空重编（两轴复核处理完的最终形态；基线 160 步、ASan 160 步、硬化 160 步），零告警；ctest 198/198 全绿 ×3（基线 14.58s / ASan 62.90s / 硬化 15.05s），无消毒器输出。ctest 条目数不变。

#### 范围外发现与未尽事项

- 模板参数 `T` 的变量没有前缀规则：`src/core/bytes.cpp` 两处、`src/xlsx/writer.cpp` 一处。
- clangd 的改名会漏掉经函数调用返回值再取成员的引用，后面四张改名票若涉及成员，必须以构建结果为准；AST 索引看不到作模板实参的引用与跨模块对导出常量的引用。
- 仓库没有 `.clang-format`，实测最接近的配置仍不能逐字节复现现有文件。本票的格式同步靠「四个条件同时成立才采纳」，脚本在 `E:\Temp\cppxls_review\work\t28\tools\fmt_sync.py`（不入库，`E:\Temp` 可能被清理），后面几张改名票可以照用。
- README 质量基线的写法约定在存量代码里没有落实的两类：`crypt.cpp` 里 `md5_span` 的两参 span 从 `data()` 构造；`text.cpp` 的 `utf8_push` 用 C 数组作局部缓冲。C 数组的元素变量按元素类型取 `ch_` 前缀，与「`arr_` 只给 `std::array`」的表相比略偏。
- `cfb.cpp` 与 `ole.cpp` 各有一份同值的 CFB 标记常量（都在匿名命名空间），本票只统一了名字，没有合并定义。
- 对拍只在基线编排做；另两个编排没有留存改前的可执行文件。

### formula 存量风格（issue #40）

阶段⑤的第二张。`src/formula` 的存量变量名按 `ARCHITECTURE.md`「命名前缀扩展」的前缀表与缩写表改名，命名空间作用域的具名常量统一为 `kCamelCase`，`const` 局部去掉 `k`，类类型变量补花括号初始化。行为不变，以改前改后的等价性比对与函数级反汇编对比代替红灯。本票没有开子代理，两个轴的检查在主上下文里做，记在「自查」。

#### 改前的事实

- 工具沿用 issue #39 的那一套（AST 枚举、干跑改名、clangd 交叉核对、格式同步），从 `work\t28\tools` 复制到 `work\t29\tools`，不入库。模块六个文件 590 处声明：合规 222，不适用 80（具名常量 10、数据成员 52、无名形参 10、lambda 的无名形参 5、结构化绑定的分解声明 3），要改 288——`const` 局部带 `k` 126、只有缩写没有助记符 109、前缀写错 46（`o_`、`int4_`、`int8_`、`kint4_`、`kstr_`）、没有前缀 7。
- 命名空间作用域的具名常量 10 个，没有一个是 `kCamelCase`，两种写法并存：类型段大写的 `kInt4_prec_*` 八个与 `kArr_funcs`，类型段小写的 `kst_depth_max`。
- 数据成员 52 个，6 个不符合前缀表：`Node::str`、`Node::int4_prec`、`RpnReader::sp`、`RpnReader::int4_drow`、`RpnReader::int4_dcol`、`RpnReader::result`。
- 类类型变量没有初始化式的：局部 25 处、成员 2 处（`RpnReader::vec_stack`、`FuncDef::str_name`）。标量局部变量都带初始化式。

#### 做法

- 顺序。先改具名常量：10 个、62 处引用全在模块内，AST 索引一处不漏。重导 AST 之后把六个文件并成一份计划一次落盘，接口单元 `formula.cppm` 的两个形参（`fn_parse_cmp` 的 `ps`、`emit` 的 `out`）与 `parse.cpp`、`emit.cpp` 里的定义随同一次写入改掉。共 294 处声明（变量 288 加数据成员 6）、1222 个 token：`decode.cpp` 208 处 812 个、`parse.cpp` 59 处 276 个、`emit.cpp` 15 处 81 个、`lex.cpp` 7 处 42 个、`func_table.cpp` 3 处 9 个、`formula.cppm` 2 处 2 个。
- 工具补了一处。AST 索引原先只记数据成员的声明，不记成员访问——`MemberExpr` 在 JSON 里带的是 `referencedMemberDecl` 而不是 `referencedDecl`——issue #39 因此只能单靠 clangd 改成员名。补上之后，6 个成员的改名也进了两个引擎的 token 核对。
- 干跑。AST 的 token 集合与 clangd 改名的 token 集合相同（各 1222，两边都没有多出的），六个文件 clangd 报错 0 → 0。
- 人工定名 117 处（含本条末尾两处改取的机械建议）。两个贯穿模块的状态体按用途叫 `rd_state`（`RpnReader&`，46 处形参）与 `ps_state`（`Parser&`，29 处）；装 rgce 字节流的 `OutBytes` 叫 `ob_rgce`。其余按各自的用途：`Tok` 变量 `tok_op`、`tok_ident`、`tok_cur`，`Node` 的只读形参 `node_left` / `node_right`、入栈的 `node_in`、出栈的 `node_top`，`Ast` 局部 `ast_call`、`ast_range`、`ast_ref`、`ast_num`、`ast_str`、`ast_bool`、`ast_err`、`ast_miss`、`ast_right`，`RefField` 的只读形参 `ref_source`、区域的首个引用 `ref_first`、返回值 `ref_out`，`char` 的 `ch_in` 与 `ch_cur`（与 core 一致），`FuncDef` 的 `def_entry`，`DepthScope` 的 `scope_guard`；`kFp`、`kfp` 改 `fp8_v`，`str16` 改 `str16_text`。机械建议被改取两处：`ref_text` 里 `ku4_col` 去掉 `k` 后撞形参 `u4_col`，改 `u4_col_idx`；`emit` 里 `ku4_step` 去掉 `k` 后与同函数里局部结构体的成员 `Frame::u4_step` 同名，改 `u4_step_cur`。
- 花括号初始化 27 处：局部 25、成员 2。`Parser::vec_toks` 是引用成员，不能带默认成员初始化式，不在此列。模块里没有带实参的圆括号构造。
- 折行。改名后超过 80 列的行由 4 行变成 39 行。`fmt_sync.py` 以 clang-format 的输出作规范形态采纳 58 块（四个条件同 issue #39）；剩下 10 处 clang-format 没有折回——函数签名 7 处（5 处带 `->` 的换行）与 3 条语句——手工折，其中 `fn_push_str_token` 那一条语句取 clang-format 在等效宽度下的输出。最终剩 2 行超过 80 列，是改动前就超长、本票没有触碰的行（`u16_units_to_utf8` 里的两行）。
- 手工折行出过一处错，落盘前被 token 比对拦下：`fn_push_str_token` 里 `subspan(rd_state.st_pos, u2_cch)` 被写成 `subspan(rd_state.st_pos)`，少了长度实参，BIFF5 字符串的解码长度会从「本 token 的字符数」变成「RPN 的余量」。还原后改用 clang-format 的折法。折行前后六个文件去掉全部空白后 token 相同。

#### 自查

- token 端到端比对。改前（`HEAD`）与最终形态按 token 比较（去掉全部空白，字符串字面量整体算一个）：差异只有两类——标识符替换 1284 个 token、共 122 对（改名 1222 个加常量 62 个），每一对都在计划里，计划里的 107 个旧名字全部出现；`{}` 插入 27 处。没有别的差异。
- 分诊终态。590 处声明里 510 处合规，其余 80 处是不适用的那几类；52 个数据成员逐个按前缀表判过，全部合规；命名空间作用域的名字全部是 `kCamelCase`；六个文件里没有 `k…_…` 形态的名字。
- 格式。新增行没有注释、没有非 ASCII 字节、没有行尾空白，六个文件都是 CRLF、与检出时一致；奇数缩进的新增行都是对齐左括号的续行。
- 规格轴对照验收项：「模块内变量名符合前缀表」「常量命名统一」「三编排零告警，ctest 全绿」逐条成立；「类类型变量均用花括号初始化」除引用成员外成立；「行为不变」见下一小节。
- `ARCHITECTURE.md` 差异提示里的两个例子 `kInt4_prec_cmp`、`kArr_funcs` 随本票消失，换成仍然存在的 `kSt_eocd_fixed`、`kSt_max_scan`。

#### 等价性验证

- 行为对拍，三编排各做一遍（改前的可执行文件三份都留存在仓库之外，补上 issue #39 只对拍基线编排的缺口）：每编排 34 项，合计 102 项，99 项逐字节相同——`xls_unit --all` 与 `--list`、示例程序的四份产物、带随机盐的加密产物交叉解密后的四份转储、25 份 CSV 转储、模糊扫描的输入数与切点数；不同的是三个编排各自的 `bench_save`，只有耗时数字不同，遮掉数字后相同。
- 七条交叉对拍脚本（xlrd、xlwt、openpyxl）配改前与改后的程序各跑一遍：退出码与输出相同。
- 函数级反汇编对比（规范化地址与相对位移之后逐指令比）。`xls_unit` 基线编排 3035 个函数里 3032 个逐指令相同，硬化 3062 里 3059 个，ASan 4162 里 4158 个。指令级有差异的只有 formula 的 `fn_add_bin`（152 → 153 条）、`fn_add_unary`（142 → 143）、`fn_parse_primary`（1701 → 1701），ASan 编排多一个 `decode_rpn_impl`（239 → 234）：都是 `Ast`、`RpnReader` 这类聚合的花括号初始化「先清零、再默认构造」引起的寄存器分配与清零写入位置的变化，与 issue #39 同一类。解码（`fn_run`、`fn_run_ref` 及各 `fn_read_*`、`fn_push_*`）、发射、词法各函数在三个编排里逐指令相同。基线编排的其余可执行文件：`xls_bench` 683 个全部相同，`xls_bench_xlsx` 976 里 973 个、`xls_csv_dump` 920 里 917 个、`xls_write_demo` 657 里 654 个、`xls_bench_save` 620 里 617 个、`xls_xlsx_write_demo` 365 个全部相同，不同的都是同样那三个函数。

#### 构建

三编排增量构建零告警；最终形态三编排各做一次清空重编（基线 162 步、ASan 162 步、硬化 162 步），零告警；ctest 198/198 全绿 ×3（基线 11.80s / ASan 40.74s / 硬化 12.11s），无消毒器输出。ctest 条目数不变。

#### 范围外发现与未尽事项

- 引用成员不能带默认成员初始化式，`Parser::vec_toks` 是模块里唯一没有初始化式的类类型成员；它在使用处由 `Parser ps_state{*res_toks}` 聚合初始化。
- `u16_units_to_utf8` 里两行改动前就超过 80 列，本票没有触碰，未折。
- issue #39 的 AST 索引不记成员访问，本票的工具副本已补；后面三张改名票（issue #41–#43）若涉及数据成员，用 `work\t29\tools` 这一份。
- 机械保留的弱助记符：`i8_v`、`fp8_v`、`u1_b`（`u1_b` 是数组常量里的布尔字节）。
- issue #37、#38、#39 的提交都已落盘，issue 仍未关闭、也没有关闭评论。

### xls 存量风格（issue #41）

阶段⑤的第三张。`src/xls` 五个文件的存量变量名按 `ARCHITECTURE.md`「命名前缀扩展」的前缀表与缩写表改名，命名空间作用域的具名常量统一为 `kCamelCase`，`const` 局部与非 `const` 形参去掉 `k`，类类型变量补花括号初始化。行为不变，以改前改后的等价性比对与函数级反汇编对比代替红灯。同 issue #40，没有开子代理，两个轴的检查在主上下文里做。

#### 改前的事实

- 模块五个文件 589 处声明：合规 213，不适用 118（具名常量 30、数据成员 66、无名形参 13、lambda 的无名形参 8、结构化绑定的分解声明 1），要改 258——`const` 局部与形参带 `k` 71、只有缩写没有助记符 96、名字借用的是别的类型的缩写 54（`WriteWorkbook& wb`、`WriteSheet& ws`、`WriteCell& cell`、`WriteFont& font`、`RecCursor cur`、`SharedDef def` 等）、前缀写错 24、没有前缀 13。
- 命名空间作用域的具名常量 30 个里 29 个不是 `kCamelCase`，都在 `writer.cpp`（`ku2_rec_*`、`ku2_max_*`、`kst_*`、`kstr_name_bad`）；`xls.cppm` 的 `kStRecHeader` 已经是。
- 数据成员 66 个，5 个不符合前缀表：`GlobalsState::wb`、`GlobalsState::cur`、`SheetState::wb`、`SheetState::cur`（都是引用成员）与 `SheetState::ws`。
- 类类型变量没有初始化式的：局部 25 处；成员没有。标量局部变量都带初始化式。

#### 做法

- 顺序同 issue #40：先改常量（29 个，引用全在模块内），重导 AST，五个文件并成一份计划一次落盘。`xls.cppm` 是接口单元，`parse_worksheet`、`write_workbook_*` 的形参与 `rec_next`、`read_xl_string`、`src_get_u8`、`src_get_u2` 的内部声明随同一次写入改掉。共 262 处声明（变量 258 加引用成员 4）、1411 个 token：`reader_sheet.cpp` 102 处 581 个、`writer.cpp` 71 处 415 个、`reader_globals.cpp` 52 处 259 个、`reader_stream.cpp` 26 处 145 个、`xls.cppm` 11 处 11 个。
- 干跑：AST 1407 个 token、clangd 1411 个，多出的 4 个是 `GlobalsState`、`SheetState` 聚合初始化里的指名设计符（`.wb`、`.cur` 各两处）——AST 索引不记设计符，clangd 一并改了；五个文件 clangd 报错 0 → 0。
- 成员复核补了一处。分诊对数据成员一律记「不适用」，成员靠单独的清单；第一轮清单列了四个引用成员，逐个按前缀表判过之后发现漏了 `SheetState::ws`，单独改了一次（22 个 token，两引擎相同）。后面两张改名票先把成员逐个判完再列清单。
- 人工定名 156 处，另加 5 个成员。贯穿模块的状态体叫 `sh_state`、`gl_state`、`src_state`；记录游标 `RecCursor& cur` 叫 `rcur_scan`，与 core 的 `cur_scan` 同一叫法；记录体 `std::span<const std::byte> sp` 叫 `sp_body`；指向单元格的裸指针 `p` 叫 `p_cell`。按可变性：`const core::Workbook& wb` 叫 `wb_source`、`core::Workbook& wb` 叫 `wb_target`；写出侧的 `const WriteWorkbook& wb` 叫 `wwb_source`（原先借用的是 `core::Workbook` 的缩写），`const WriteSheet& ws`、`const WriteCell& cell`、`const WriteFont& font` 依次叫 `sheet_source`、`wcell_source`、`wfont_source`；被写入的 `OutBytes& out` 叫 `ob_target`、`SheetDims& dims` 叫 `dims_target`。按用途：建好后推进容器的条目叫 `sinfo_out`、`font_out`、`format_out`、`xf_out`、`sdef_out`、`wb_out`、`wfont_out`；`PendCell& pend` 分成刚挂起的 `pcell_new` 与遍历中的 `pcell_cur`，只读的 `const SharedPend& pend` 叫 `pend_source`。成员：`GlobalsState::wb` 被写入，叫 `wb_target`；`SheetState::wb` 只读，叫 `wb_source`；两个 `cur` 叫 `rcur_scan`，`SheetState::ws` 叫 `ws_out`。
- 分诊终态：589 处声明里 471 处合规，其余 118 处是不适用的几类；66 个数据成员逐个判过，全部合规；命名空间作用域的名字全部是 `kCamelCase`。
- 花括号初始化 25 处，全是局部。工具第一轮只报出 23 处：它把「循环体里的局部变量」也归成 for-range 变量而跳过了 `fn_sheet_flush_pend` 里的 `vec_out` 与 `cell_out`，直接扫 AST 的 VarDecl 才找出来；工具的分类过滤已改（for-range 循环变量自带初始化式，不会被误报）。热路径（`parse_worksheet` 的记录循环、`fn_store`、`fn_sheet_cell_text`）里没有要补的；落在读侧的只有 `read_xl_string` 的 `std::string str_out{}`，`std::string` 有用户提供的默认构造函数。
- 折行。改名后超过 80 列的行由 2 行变成 85 行。`fmt_sync.py` 采纳 85 块，剩下 18 处（都是函数签名与一处 `return`）手工折。clang-format 对 `if` 条件里的指针声明会写成 `core::Cell * p_cell`（星号前留空格）或在星号后断行，与仓库的左对齐写法不一致，8 处手工改回并重新对齐 6 条续行。最终五个文件没有超过 80 列的行，折行前后去掉全部空白后 token 相同。

#### 自查

- token 端到端比对（同 issue #40）：差异只有标识符替换 1500 个 token、共 129 对（改名 1433 个加常量 67 个），每一对都在计划里，计划里的 114 个旧名字全部出现；`{}` 插入 25 处。没有别的差异。
- 直接扫 AST 核对花括号初始化：`src/core`、`src/ole`、`src/formula`、`src/xls` 四个已改完的模块里，没有初始化式的 VarDecl 只剩结构化绑定的隐藏变量。
- 格式。新增行没有注释、没有非 ASCII 字节、没有行尾空白，五个文件都是 CRLF、与检出时一致；没有右对齐或在星号后断行的指针声明。
- 规格轴对照验收项：「模块内变量名符合前缀表」「常量命名统一」「三编排零告警，ctest 全绿」逐条成立；「类类型变量均用花括号初始化」成立——模块里的类类型局部变量都带初始化式，四个引用成员由聚合初始化的指名设计符绑定；「行为不变」见下一小节。
- `ARCHITECTURE.md` 差异提示里随本票消失的例子（`ku2_ver`、`kst_chars`、`kst_font_count_max`、`kst_label_body_max`、`info`、`def`）换成或删成改完后仍然存在的名字。

#### 等价性验证

- 行为对拍，三编排各 34 项共 102 项，99 项逐字节相同，不同的是三个编排各自的 `bench_save`，只有耗时数字不同。七条交叉对拍脚本配改前与改后的程序各跑一遍：退出码与输出相同。
- 函数级反汇编对比。`xls_unit` 基线编排 3035 个函数里 3034 个逐指令相同，硬化 3062 个全部相同，ASan 4162 个里 4161 个。指令级有差异的只有 `load_workbook`（基线 1036 → 1036 条，ASan 2908 → 2904 条），来自 `core::Workbook wb_out{};` 的「先清零、再默认构造」，每个工作簿打开时走一次。`parse_worksheet`、`fn_store`、`fn_sheet_cell_text`、`fn_sheet_flush_pend`、`read_xl_string` 等读侧路径与整个写出路径逐指令相同，所以没有另跑基准。基线编排的其余可执行文件：`xls_bench` 683 里 682 个相同；`xls_bench_xlsx` 976 里 975 个相同；`xls_csv_dump` 920 里 919 个相同；`xls_write_demo` 657 里 657 个相同；`xls_xlsx_write_demo` 365 里 365 个相同；`xls_bench_save` 620 里 620 个相同（不同的都是 `load_workbook`）。

#### 构建

最终形态三编排各做一次清空重编（基线 162 步、ASan 162 步、硬化 162 步），零告警；ctest 198/198 全绿 ×3（基线 11.60s / ASan 61.60s / 硬化 12.43s），无消毒器输出。ctest 条目数不变。

#### 范围外发现与未尽事项

- 导出函数的形参名随本票变了（`parse_worksheet` 的 `wb_source`、`write_workbook_*` 的 `wwb_source`），调用点按位置传参，不受影响。
- `Test` 里有 46 处 `cppxls::xls::WriteWorkbook` 的变量叫 `wb`、7 处 `cppxls::xlsx::WriteWorkbook` 的变量叫 `wb`，按缩写表该是 `wwb`，归 issue #43。
- 改名工具的两处缺陷在本票暴露并已在 `work\t30\tools` 的副本里改掉：花括号初始化的工具跳过循环体里的局部变量（已改）；AST 索引不记成员访问（issue #40 已补），也仍不记指名设计符（只能靠 clangd）。后面两张改名票用这一份。
- clang-format 在 `if` 条件的指针声明上不保持左对齐，`fmt_sync.py` 的「去掉空白后 token 相同」条件拦不住它；issue #39 与 issue #40 改过的文件里没有这种形态。
- issue #37、#38、#39 的提交都已落盘，issue 仍未关闭、也没有关闭评论。

### xlsx 存量风格（issue #42）

阶段⑤的第四张。`src/xlsx` 七个文件的存量变量名按 `ARCHITECTURE.md`「命名前缀扩展」的前缀表与缩写表改名，命名空间作用域的具名常量统一为 `kCamelCase`，`const` 局部去掉 `k`，类类型变量补花括号初始化。行为不变，以改前改后的等价性比对与函数级反汇编对比代替红灯。同 issue #40、#41，没有开子代理，两个轴的检查在主上下文里做。

#### 改前的事实

- 模块七个文件 833 处声明：合规 491，不适用 137（具名常量 27、数据成员 84、无名形参 16、lambda 的无名形参 7、结构化绑定的分解声明 3），要改 204——只有缩写没有助记符 150（形参 102、局部 29、for-range 18、lambda 形参 1）、名字借用的是别的类型的缩写 14、前缀写错 28（`i_`、`fp_`、`o_`、`ksp_`，以及 zlib 的 `uLongf` 写成 `st_`）、没有前缀 11；`const` 局部带 `k` 只有 1 处。另有模板形参类型 `T` 的变量 `v` 一处（`fn_value_push`），前缀表没有规则，同 issue #39 未动。
- 命名空间作用域的具名常量 27 个里 12 个不是 `kCamelCase`：`reader_common.cpp` 2 个、`reader_sheet.cpp` 2 个、`zip.cpp` 8 个；`writer.cpp` 的 15 个已经是。
- 数据成员 84 个，3 个不符合前缀表：`SheetWalk::cur`、`SheetWalk::wb`、`SheetWalk::cells`。
- 类类型变量没有初始化式的：局部 53 处、成员 18 处（`ZipFile` 与 `SeqStream` 的 `std::vector`、`std::string`、`std::map`、`std::optional` 成员）。

#### 做法

- 顺序同前两张：先改常量（12 个，引用全在模块内），重导 AST，七个文件并成一份计划一次落盘。`xlsx.cppm` 是接口单元，导出函数与非导出段的内部函数的形参随同一次写入改掉。共 207 处声明（变量 204 加成员 3）、1022 个 token：`reader_sheet.cpp` 70 处 345 个、`seq.cpp` 34 处 187 个、`reader_workbook.cpp` 26 处 162 个、`writer.cpp` 23 处 143 个、`zip.cpp` 17 处 96 个、`reader_common.cpp` 16 处 68 个、`xlsx.cppm` 21 处 21 个。
- 干跑：AST 1018 个 token、clangd 1022 个，AST 索引不记指名设计符，多出的 4 个是 `SheetWalk walk_state{.cur_scan = cur_scan, .wb_source = wb_source}` 里的两个指名设计符，以及 zlib 的函数式宏 `deflateInit2`、`inflateInit2` 的实参 `&stm_deflate`、`&stm_inflate`（AST 把宏实参里名字的位置记在展开处，索引对不上）；两处都是 clangd 改对了；七个文件 clangd 报错 0 → 0。
- 人工定名 170 处，另加 3 个成员，机械建议保留 34 处。XML 游标一律 `cur_scan`（与 core 一致，不分可变性）。按可变性：`const core::Workbook& wb` 叫 `wb_source`、`core::Workbook& wb` 叫 `wb_target`，写出侧的 `const WriteWorkbook& wb` 叫 `wwb_source`；被写入的 `SheetCells&`、`CellParts&`、`core::Worksheet&`、`core::FontInfo&`、`SharedMaster&`、`SeqCell&` 依次叫 `cells_target`、`parts_target`、`ws_target`、`font_target`、`master_target`、`scell_target`。按用途：只读的 `ZipFile`、`ZipEntry`、`ZipItem`、`ZipMeta` 叫 `zf_source`、`entry_source`、`item_source`、`meta_source`，正在建的叫 `zf_out`、`entry_out`、`wb_out`、`ws_out`、`parts_out`、`scell_out`、`sinfo_out`、`font_out`、`format_out`、`xf_out`、`col_out`；遍历条目的循环变量叫 `entry_cur`，`fn_touch` 刚建出的单元格引用叫 `cell_new`；状态体 `SheetWalk`、`SeqStream` 叫 `walk_state`、`stream_state`（`SeqStream` 正在建的局部叫 `stream_out`）；`XmlPick3` 取到的属性叫 `pick_attr`，包镜像的字节叫 `sp_pkg`，zlib 的 `z_stream` 按用途叫 `stm_deflate`、`stm_inflate`。成员：`SheetWalk::cur` 叫 `cur_scan`，`SheetWalk::wb` 叫 `wb_source`，`SheetWalk::cells` 叫 `cells_out`。
- 分诊终态：833 处声明里 695 处合规，不适用 137 处，待改的只剩模板形参 `T` 的 `v`；84 个数据成员逐个判过，全部合规；命名空间作用域的名字全部是 `kCamelCase`。
- 花括号初始化 71 处：局部 53、成员 18。成员这次先逐个判过再列清单，没有漏；局部的清单来自改过分类过滤的工具（issue #41 的教训），另用直接扫 AST 的 VarDecl 核对过。
- 折行。改名后超过 80 列的行由 4 行变成 64 行，`fmt_sync.py` 采纳 67 块，剩下 9 处（都是函数签名）手工折，最终七个文件没有超过 80 列的行；没有出现 issue #41 那种指针写法的偏差。`seq.cpp` 在工作区是 LF 行尾（其余六个文件是 CRLF），各自保持不变。

#### 自查

- token 端到端比对（同 issue #40）：差异只有标识符替换 1054 个 token、共 74 对（改名 1022 个加常量 32 个），每一对都在计划里，计划里的 52 个旧名字全部出现；`{}` 插入 71 处。没有别的差异。
- 格式。新增行没有注释、没有非 ASCII 字节、没有行尾空白；没有右对齐或在星号后断行的指针声明。
- 规格轴对照验收项：「模块内变量名符合前缀表」「常量命名统一」「三编排零告警，ctest 全绿」逐条成立；「类类型变量均用花括号初始化」成立——模块里的类类型变量都带初始化式（引用成员由聚合初始化的指名设计符绑定）；「行为不变」见下一小节。
- `ARCHITECTURE.md` 差异提示里随本票消失的例子（`kSt_eocd_fixed`、`kSt_max_scan`、`pend`）换成或删成改完后仍然存在的名字。

#### 等价性验证

- 行为对拍，三编排各 34 项共 102 项，99 项逐字节相同，不同的是三个编排各自的 `bench_save`，只有耗时数字不同。七条交叉对拍脚本配改前与改后的程序各跑一遍：退出码与输出相同。
- 函数级反汇编对比。`xls_unit` 基线编排 3035 个函数里 3029 个逐指令相同，硬化 3062 个里 3056 个，ASan 4162 个里 4158 个。指令级有差异的只有 `fn_seq_open`（基线 1635 → 1631 条）、`load_xlsx`（基线 1625 → 1631 条）、`fn_walk_styles`（基线 1106 → 1109 条）、`zip_open_owned`（基线 577 → 577 条）、`parse_xlsx_worksheet`（基线 266 → 265 条）、`fn_walk_sheet`（基线 3596 → 3596 条），都是花括号初始化对聚合「先清零、再默认构造」引起的变化。前五个每个工作簿或每个工作表走一次；`fn_walk_sheet` 在完整管线的工作表解析路径上，指令数不变，只有一条 `dec %eax` 挪了位置。`fn_walk_sst`、`fn_read_text`、`fn_walk_row` 等完整管线的内层函数与顺序流式的 `seq_cell_next`、`fn_seq_read_cell` 等逐指令相同。基线编排的其余可执行文件：`xls_bench` 683 里 683 个相同；`xls_bench_xlsx` 976 里 970 个相同；`xls_csv_dump` 920 里 915 个相同；`xls_write_demo` 657 里 657 个相同；`xls_xlsx_write_demo` 365 里 365 个相同；`xls_bench_save` 620 里 620 个相同。
- 基准。接口单元变了，基准程序的代码布局跟着变：`xls_bench_xlsx` 里 `parse_file_pass`、`seq_cell_next`、`fn_walk_sheet` 等函数的地址比改前前移 48 字节（`xml_next` 不变）。按「多峰格与测量方法」的约定测：绑定性能核，改前、改后、改前的第二份副本三方交错，拉丁方轮换先后，24 轮（逐轮读数在仓库之外的 `work\t31\bench1`）。单峰格里没有一格改后比两份改前标签的中位数都慢 5% 以上。xlsx 各单峰格（dense、rich、sparse、sst 的 open、sheets、seq）改后对两份改前在 −2.8% 到 +1.7% 之间，其中 sst 两档的 seq 一致偏慢 1.0% 到 1.7%；`rich M`、`sparse M` 的工作表解析只有 1.2 到 1.8 毫秒，打印粒度 0.1 毫秒，改后的中位数落在两份改前标签之间。没有改动的代码也偏慢：KDF 段的均值一致慢 4.3% 到 4.5%，而它的函数逐指令相同；xls 的 `dense L` 工作表解析慢 1.1% 到 1.4%，而本票没有动 xls。这与地址平移 48 字节相符，是 issue #35、issue #36 记录过的布局效应，不是改名或花括号初始化引起的。多峰格（xls 的 `dense M`、`sst M` 的工作表解析）的逐轮读数在快慢两峰之间跳：`dense M` 的中位数 A、B、C 是 4.1、4.1、3.05 毫秒，均值是 3.99、4.00、3.29 毫秒；`sst M` 是 1.7、1.9、1.75 与 1.76、1.88、1.77 毫秒。按约定只看最小值与更大语料的同路径格子：`dense M` 的最小值 2.1、2.6、2.4 毫秒（快峰在 2.4 毫秒上下），对应的单峰格 `dense L` 是 18.25、18.5、18.3 毫秒（改后 +1.4%、+1.1%）；`sst M` 的最小值 1.6、1.7、1.6 毫秒，对应的 `sst L` 是 28.7、28.15、28.85 毫秒（改后 −1.9%、−2.4%）。判定：没有回退。

#### 构建

最终形态三编排各做一次清空重编（基线 162 步、ASan 162 步、硬化 162 步），零告警；ctest 198/198 全绿 ×3（基线 10.91s / ASan 40.68s / 硬化 12.00s），无消毒器输出。ctest 条目数不变。

#### 范围外发现与未尽事项

- 导出函数的形参名随本票变了（`parse_xlsx_worksheet` 的 `wb_source`、`write_workbook_*` 的 `wwb_source`、`seq_*` 的 `stream_state` 等），调用点按位置传参，不受影响。
- 模板形参类型 `T` 的变量没有前缀规则，`fn_value_push` 的 `v` 未动，同 issue #39 提请裁定的一处。
- `seq.cpp` 在工作区是 LF 行尾、其余源文件是 CRLF（`core.autocrlf` 只在检出时转换，后来由脚本写入的文件保持写入时的行尾）；仓库里的 blob 都是 LF，`git diff` 不受影响。
- AST 索引仍不记指名设计符，聚合初始化里的设计符只能靠 clangd 改；后面一张改名票（issue #43）同样会有这几个 token 的差额。
- issue #37、#38、#39 的提交都已落盘，issue 仍未关闭、也没有关闭评论。

### Test 存量风格（issue #43）

阶段⑤的最后一张。`Test` 下全部 C++ 代码（25 个 `.cpp`、2 个接口单元、4 个头文件；Python 脚本按票面不在此列）的存量变量名按 `ARCHITECTURE.md`「命名前缀扩展」的前缀表与缩写表改名，命名空间作用域的具名常量统一为 `kCamelCase`，类类型变量补花括号初始化，手搭夹具里的记录号等魔数换成集中定义的具名常量。行为不变，以改前改后的等价性比对、`-Wshadow` 对比与 token 端到端比对代替红灯。同前三张，没有开子代理，两个轴的检查在主上下文里做。32 文件 +6238/−5891。

#### 改前的事实

- `Test` 下 3560 处声明：合规 1770，不适用 446（具名常量 46、数据成员 112、无名形参 24、lambda 的无名形参 248、结构化绑定的分解声明 16），要改 1334——`const` 局部带 `k` 222、没有前缀 303、只有缩写没有助记符 496、名字借用的是别的类型的缩写 126、前缀写错 187。模板形参类型 `Fn` 的 `fn_tick` 一处，前缀表没有规则，未动。
- 具名常量 46 个里 39 个不是 `kCamelCase`：`karr_*`、`kt_blk_*`、`kstr_*`、`kst_*` 的下划线写法，以及 `kstReportMax`、`kstSampledCuts` 的类型段小写。
- 数据成员 112 个，13 个不符合前缀表：两份基准计时结构的 11 个 `fp_ms_*`、一个 `const char*` 的 `ch_text`、`ByteBuilder::vec`。
- 类类型变量没有初始化式的：局部 465 处、成员 5 处。
- 夹具里的魔数：记录号与 BOF 记录体字段的十六进制字面量 249 处散在 7 个文件（`0x0203` 29 处、`0x0809` 24 处、`0x003C` 23 处、`0x00FC` 17 处）；CFB 的扇区大小与链尾标记在 `fixture.cpp` 的两个函数里各定义一遍（10 行局部常量），另有 11 处直接写字面量；BIFF 记录体上限 8224 在 `corpus.cpp` 与 `case_corpus.cpp` 各定义一遍。

#### 做法

- 常量先行（39 个）。`rename_consts.py` 按 AST 引用改，`using` 声明里的引用 AST 不记：`xml_fixtures.hpp` 的常量在 `fuzz_xml_truncate.cpp` 有 24 条 `using` 声明、注册表在 `unit.cpp` 有 1 条，构建报错指出后手工补齐。注册表 `kArrCases` 的名字在 `Script/gen_unit_cases.py` 的 `TABLE_OPEN` 与 `Script/check_unit_cases.py` 里各硬编码一份，后者改成引用前者，前者随改名同步；`unit_registry` 条目照常通过。
- 改名分三批落盘，工具同前几张票。第一批 1346 处声明（变量 1334 加成员 12）、6447 个 token：干跑里 AST 6446 个、clangd 6447 个，31 个文件 clangd 报错 0 → 0。clangd 自己会拒绝真冲突（`kstr16_pw` 改 `str16_pw` 撞上同作用域的 `str16_pw`，改名请求被拒，改成 `str16_view`），同函数里不同作用域的同名则放行（lambda 内的局部与外层的常量）；为确认没有引入遮蔽，改前改后各用 `-Wshadow` 把 25 个测试翻译单元编了一遍，告警集合都是 0。`ByteBuilder::vec` 是导出实体的成员，clangd 的事后诊断读到的是旧模块文件（issue #39 记录过），单独改：声明 1 个 token 加 60 处 `.vec` 访问（全仓只有这一个成员叫 `vec`）。第二、三批共 7 处是前缀表补了两行之后才判得出的（`std::expected` 的 `res`、`directory_entry` 的 `entry`、`CorpusCell const&` 的 `first` 与 `last`）。合计 1354 处声明、6544 个 token。
- 定名 925 处靠规则或人工，机械建议保留 414 处。`core::Result` 的 `res` 按初始化式里被调函数的首词取名（`res_parse`、`res_open`、`res_write`、`res_seq`、`res_encode`），同函数撞名时取两个词、三个词；打开后的工作簿叫 `wb_open`，正在搭的叫 `wwb_out`、`sheet_out`、`spec_out`、`bb_out`；只读的形参与 for-range 变量用 `_source`、`_cur`，被写入的用 `_target`；以内容命名的 `ByteBuilder` 加前缀、保留原名（`bb_label_cut`、`bb_rgce_arr`）；`wb2`、`res0`、`sheet1`、`font0` 这类「短名加序号」改成 `wb_2`、`res_0`、`sheet_1`、`wfont_0`；仿照库常量起名的局部（`kStSector`、`ku4End`、`kFpNan`）去掉 `k` 并换成蛇形（`st_sector`、`u4_end`、`fp8_nan`）。机械建议被改取 28 处。
- 分诊终态：3589 处声明里 3099 处合规，487 处不适用，剩下 3 处是工具没认出类型、名字形态合规的（`fn_tick`、`ccell_first`、`ccell_last`）。112 个数据成员逐个判过，全部合规；命名空间作用域的名字全部是 `kCamelCase`。
- 花括号初始化 470 处：局部 465、成员 5。工具原先会把 for-range 变量也当成没有初始化式，补了一条「名字后面是冒号就跳过」。
- 魔数集中定义。`Test/fixture.cppm` 新增 41 个具名常量：30 个记录号（`kU2RecBof` 一类），其中 29 个从 `core::Record` 转换而来，库里没有的 `kU2RecDimensions{0x0200}` 写一次；BOF 记录体里的版本号与子流类型 `kU2Biff5`、`kU2Biff8`、`kU2SubGlobals`、`kU2SubSheet`；CFB 布局 `kStSector`、`kStMini`、`kU4EndOfChain`、`kU4FreeSect`、`kU4FatSect`、`kStCutoff` 与 BIFF 的 `kStRecBodyMax`，名字照库里的同名常量（库里的在匿名命名空间里，测试用不到，这里是测试侧唯一的一份）。共替换 260 处字面量：记录号与 BOF 字段 249 处、布局数字 11 处；`fixture.cpp` 的两组局部常量（10 行）与两处 `st_rec_body_max` 删除，引用改用集中定义。替换是按值做的全词替换，上下文不认识的 8 处逐个看过，其中一处是误替换（`case_xlsx_read.cpp` 里列旗标的掩码 `0x0005` 不是 BOF 字段），已还原。`case_corpus.cpp` 为此导入夹具模块。
- 折行。改名后超过 80 列的行远多于 `HEAD` 的 42 行：`fmt_sync.py` 采纳 440 块；另用同一套 clang-format 配置把本票没有触碰的长行也折了一遍（只收「输入侧含超长行、token 不变、折后不超过 80 列、不含 `->` 换行」的块，20 块去掉 25 行）；再手工折 12 处。最终剩 7 行超过 80 列，都是字符串字面量本身超长（81 到 149 列），拆字面量会改 token，未动。

#### 自查

- token 端到端比对。第一份计划在后续批次里被同名文件覆盖，为做这项比对在仓库之外用 `git worktree` 检出 `HEAD` 完整构建一次，重导 AST 并原样重算计划（1351 项，是三批的并集），比对完工作树即删除。改前与最终形态的差异：标识符替换 6660 个 token、584 对，每一对都在计划或集中定义的替换表里；数字字面量换成具名常量 260 处，每一处的字面量值与常量值相等（从 `core::Record` 转换来的按枚举值核对）；`{}` 插入 467 处；删除的 10 行局部常量定义与新增的 1 行导入逐条核对。`fixture.cppm` 与两个脚本的差异人工读过。没有别的差异。
- `-Wshadow`：25 个测试翻译单元改前改后各编一遍，告警集合都是 0。
- 格式。新增行没有注释、没有行尾空白；非 ASCII 字节只在 `case_xls_string.cpp`（6 个）与 `case_xlsx_write.cpp`（95 个），与 `HEAD` 相同；7 个文件在工作区是 LF 行尾、其余是 CRLF，各自保持不变；没有右对齐或在星号后断行的指针声明。
- 规格轴对照验收项：「测试代码内变量名符合前缀表」「常量命名统一」「类类型变量均用花括号初始化」逐条成立；「夹具里的记录号等魔数有具名定义，不再散落」成立——仍写字面量的是 BOF 之外的记录体字段值（默认 XF 索引、字体粗细、列旗标掩码这一类）与 `pad_rec` 用的填充记录号 `0x0001`；枚举值按 issue #44 的票面留给那一张；「三编排零告警，ctest 全绿」见「构建」。

#### 等价性验证

- 行为对拍，三编排各 34 项共 102 项，99 项逐字节相同（`xls_unit --all` 与 `--list` 的输出里有全部 188 个用例的结果与消息），不同的是三个编排各自的 `bench_save`，只有耗时数字不同。七条交叉对拍脚本配改前与改后的程序各跑一遍：退出码与输出相同。
- 函数级反汇编对比：五个可执行文件里库的代码（`core`、`ole`、`formula`、`xls`、`xlsx` 五个命名空间）逐指令相同；`xls_unit` 里 76 个函数指令级不同，都在测试代码里（花括号初始化与静态初始化），以行为对拍为准。库的源码本票没有动，所以没有跑基准。

#### 构建

最终形态三编排各做一次清空重编（基线 162 步、ASan 164 步、硬化 164 步），零告警；ctest 198/198 全绿 ×3（基线 12.34s / ASan 43.20s / 硬化 12.67s），无消毒器输出。ctest 条目数不变。

#### 范围外发现与未尽事项

- 前缀表补了两行（`std::expected` → `res_`、`std::filesystem::directory_entry` → `dentry_`），已同步进 `ARCHITECTURE.md`；模板形参类型的变量仍没有规则（`fn_value_push` 的 `v`、`best_of` 的 `fn_tick`）。
- 改名工具的三处缺陷在本票暴露并已改：`rename_apply.py` 对「别的文件里引用本文件成员」的 token 会误判成改了不该改的名字（旧名字集合改成全计划的并集）；花括号工具把 for-range 变量当成没有初始化式；`rename_consts.py` 看不到 `using` 声明里的引用，只能靠构建报错指出。
- 第一份计划被后续批次覆盖，token 比对靠重建 `HEAD` 工作树重算；后面若再分批落盘，每批的计划要另存文件名。
- 测试侧仍有字面量的几类：BOF 之外的记录体字段值、zip 的本地头与中央目录签名、XML 片段里的命名空间与属性值；它们各只在一两处出现，没有集中。
- 7 行超长行是字符串字面量（81 到 149 列），未拆。
- issue #37、#38、#39 的提交都已落盘，issue 仍未关闭、也没有关闭评论。

### 枚举值命名统一（issue #44）

阶段⑤的收尾。全库带 `e` 前缀的 27 个枚举值改成 `kCamelCase`，README、GLOSSARY、ARCHITECTURE 里的引用同步。行为不变，以改前改后的等价性比对、函数级反汇编对比与 token 比对代替红灯。同前几张，没有开子代理。37 文件 +369/−373。

#### 改前的事实

- 首方代码（`src` 除 `third_party`、`Test`）共 24 个 `enum class`、173 个枚举值：146 个已是 `kCamelCase`，27 个带 `e` 前缀，没有别的写法，也没有一个枚举里两种前缀并存。带 `e` 前缀的分属 8 个枚举：`OpenMode`（`eFull`、`eFastRead`）、`SaveMode`（`eFull`、`eFastWrite`）、`CryptKind`（4 个）、`OoxmlCryptKind`（3 个）、`XmlKind`（5 个）、`WriteKind`（4 个），以及测试语料的 `CorpusShape`（4 个）与 `CorpusScale`（3 个）；23 个不同的名字。
- 代码里共 372 处：345 处带 `::` 限定，27 处是定义本身；没有一处出现在字符串字面量里；`using enum` 只有 `error.cpp` 的一处，波及的 `ErrorCode` 本来就是 `k` 前缀。去掉 `e` 之后没有一个枚举内部撞名。
- 文档引用：README 9 行、GLOSSARY 一条的 2 行、ARCHITECTURE 2 行；`code_review.md` 里有 27 行是各票当时的记录。

#### 做法

- 一次全词替换：34 个代码文件 372 个 token，`eXxx` 改 `kXxx`。新名字与旧名字等长，没有行的长度变化，也没有折行。
- 文档同步：README 17 处、GLOSSARY 3 处、ARCHITECTURE 2 处；`ARCHITECTURE.md`「命名前缀扩展」里「全库一次切换由 issue #44 完成」那句改成已完成的事实。`code_review.md` 里各票的小节是当时的记录，未改。

#### 自查

- token 比对：改前与最终形态逐 token 比较，差异只有 372 处枚举值改名（23 对），没有别的差异。
- 再盘一遍：173 个枚举值全部是 `kCamelCase`。
- README、GLOSSARY、ARCHITECTURE 里没有残留的 `eFull`、`eFastRead`、`eFastWrite`。

#### 等价性验证

- 行为对拍，三编排各 34 项共 102 项，99 项逐字节相同，不同的是三个编排各自的 `bench_save`，只有耗时数字不同。七条交叉对拍脚本配改前与改后的程序各跑一遍：退出码与输出相同。
- 函数级反汇编对比：`xls_unit` 与 `xls_bench_xlsx` 在三个编排里全部函数逐指令相同（库的代码与测试代码都在内：基线 3037 个与 978 个，ASan 4163 个与 1723 个，硬化 3064 个与 997 个）。所以没有跑基准。

#### 构建

最终形态三编排各做一次清空重编（基线 162 步、ASan 164 步、硬化 164 步），零告警；ctest 198/198 全绿 ×3（基线 11.86s / ASan 40.71s / 硬化 12.48s），无消毒器输出。ctest 条目数不变。

#### 范围外发现与未尽事项

- `eS`、`eM`、`eL` 改成 `kS`、`kM`、`kL`（测试语料的档位），助记符只有一个字母，形态上合规。
- `code_review.md` 历史小节里仍是旧名。
- issue #37、#38、#39 的提交都已落盘，issue 仍未关闭、也没有关闭评论。

### 最终文档同步与审查记录（issue #45）

收尾。README、ARCHITECTURE、GLOSSARY、ADR 做最终一致性核对，基准表在绑核条件下重测，本文件补整批概要。纯文档改动，没有开子代理。

#### 核对过的

- README 的 API 形态一节：五个接口单元的导出函数名与默认参数、`FormatAttachment` 的形态、`Workbook::b_xlsx`、容器嗅探、哈希与 AES、RC4 的入口名，逐一对照接口单元。
- 模型上的枚举成员名与位值；两份校验门清单里的全部上限（行、列、表数、字体数、名字长度、嵌套层数、公式文本、rgce、记录体、内联串、合并区）；ARCHITECTURE 目录树里各模块的实现单元清单；CMake 最低版本；用例数与用例文件数；第三方版本号；GLOSSARY 引用的 ADR 编号；截断模糊目标的输入数与切点数（769 与 88378，运行目标核对）。
- 以上都成立。要改的几处列在下面。

#### 改动

- README：内建函数表的条数由「190+ 项」改成 241 项（`src/formula/func_table.cpp` 的实数）；审查轮次的描述加上整批概要与本节。
- ARCHITECTURE：总体目录布局补上 `AGENTS.md`、`README.md`、`GLOSSARY.md`、`code_review.md`、`code_review_plan.md` 与 `docs/`（`adr/` 与 `agents/`），构建目录补上 `build-asan/` 与 `build-hard/`；遗留缺口里 LABEL 跨 CONTINUE 那条的「#32/#53」是旧跟踪器的编号（本仓库的 #32 是按职责拆文件），删去；新增「解码器对长运算链逐个拼串」一条。
- ADR-0004：首段的 `src/core/model.{hpp,cpp}`、`src/ole/ole.{hpp,cpp}`、`src/ole/cfb.{hpp,cpp}` 是迁到命名模块之前的路径，加一句注明现在的位置。ADR-0006：例子里的 `core::botanc` 已在 issue #34 撤下，改掉。ADR-0001 到 0003 的正文不动。
- GLOSSARY：引用全部有效，未改。
- 本文件：新增「两轴审查与修复概要」与本节。各票小节里出现的旧名（枚举值的 `e` 前缀、`reader_xml.cpp`）是当时的记录，不改。

#### 基准重测

- 方法。进程绑定在一个性能核上（逻辑处理器 0）。此前各表都不绑核，而这台机器不绑核时同一程序同一项的读数相差可达 50%。三个基准程序保持「预热 1 轮、取 N 轮最小值」的口径。分层基准用同一份程序（`68f8558e` 的 `xls_bench_xlsx.exe`）运行 11 次（两个批次，5 次与 6 次），每格取 full 总耗居中的那一次运行的读数，范围取 11 次的最小值与最大值；`xls_bench` 与 `xls_bench_save` 各运行 11 次。程序末尾的 KDF 段每轮 19.1–22.3 ms，与此前几个会话持平。
- 与旧表的关系。README 里 2026-12-06 的表（issue #20 测的）与今天重测的相比，各格偏低 7% 到 26%。这不是程序变慢：把 issue #20 的提交（`4d4de708`）编出的 `xls_bench_xlsx.exe` 与现行程序各带一份副本，四方交错运行 6 轮，L 档各格 full 总耗的中位数相差不到 4%。现行程序的 XML 扫描一段慢 3% 到 7%、网格加语义一段快 2% 到 9%，是 issue #35、#36 记录过的布局效应，总耗持平。差的是两次测量之日的机器状态：同一个旧程序今天测 xls dense L 是 19.9 ms，12-06 记的是 18.5 ms。
- 新表里 xlsx dense 与 xls rich 两格的 full 总耗逐轮读数分成两簇，旧程序也如此，README 已注明；其余读数与中位数相差不到 5%（xls dense 有一轮 18.4 ms，偏低 8%）。

#### 写出路径的回退（本票查出，尚未修复）

- 现象。`xls_bench_save` 的 kFull 在 README 里记的是 3.87–4.09 ms（2026-12-06，issue #20），今天绑核测是 5.36–5.58 ms；kFastWrite 同幅；两种模式的产物字节相同。
- 定位。把 issue #20 到 issue #36 之间的 17 个提交连同两端各自在独立的工作树里编出 `xls_bench_save`，20 个程序交错运行 10 轮（顺序每轮轮换，全部绑核）。issue #21 到 #25 与 #28 的八个提交与 issue #20 持平（kFull 中位数 4.06–4.13 ms）；issue #26（`774bd230`，库代码约定小改）是 5.57 ms，比 issue #20 的 4.07 ms 慢 36.9%；其后的各个提交都在 5.4–5.8 ms。
- 根因。issue #26 把定宽小端写助手改成「`fn_store_le` 转成字节数组，再经 `OutBytes::bytes` 追加」（成员函数改自由函数之后是 `bytes_put`）。`bytes_put` 的实现是 `vector::insert(end, first, last)`，反汇编里它直接调进 libc++ 的通用区间插入例程 `__insert_with_size`，每追加 2 个字节都要走一遍；`u16s_put` 对 UTF-16 串的每个码元各调一次 `u2_put`（当时是 `OutBytes::u16s` 与 `u2`），一次保存要进去几十万次。改之前 `OutBytes::u2` 是两次 `u1()`，各自是一条快路径上的 `push_back`。issue #36 的记录里是同一类现象（把两处栈上定长数组换成 `u4_put` 之后读数变差，当时撤回了那处替换），但没有回头查 issue #26 留下的这一处。
- 为什么此前没有被发现。issue #26 是约定小改，没有列性能验收；此后各票的行为对拍把 `bench_save` 的耗时数字当作必然不同的项去掉再比，读数本身没有人看；绑核基准只测读路径。
- 处置。本票是文档票，不在本票修。修法是让 `u2_put`、`u4_put`、`u8_put` 逐字节 `push_back`，`bytes_put` 留给整段的追加；改完重测写出基准并回填 README。归本批的收尾审查。

#### 长运算链解码的数字

- ARCHITECTURE 新登记的那一条要求写数字之前先测。临时探针直接调用 `cppxls::formula::decode_rpn`（未入库），语料是 `ptgInt` 与 `ptgAdd` 交替的链；绑核，取 21 轮最小值，三次运行。rgce 5471 字节 0.20–0.22 ms，21879 字节 1.42–1.59 ms，43759 字节 6.5–7.0 ms，65355 字节 16.3–18.6 ms；过 2 万字节之后长度加倍、耗时涨到四倍以上。
- 读侧 rgce 的长度由 FORMULA 记录里 16 位的 `cce` 字段限定，至多 65535 字节，跨 CONTINUE 拼接也受它约束；写侧另有 8204 字节的门。「单个 FORMULA 记录上限形态」在读侧是 65355 字节这一档（16339 项，公式文本 86923 字符），16–19 ms——第三轮审查记的「约 18 毫秒」复现了；写侧的上限形态（8203 字节）是 0.33–0.34 ms。不可信文件可以塞很多条读侧上限的记录，每条约 17 ms，代价是线性的。

#### 构建

纯文档改动，代码未动。提交之前照例做三编排清空重编与 ctest，结果见 issue #45 的关闭评论。

#### 范围外发现与未尽事项

- 写出路径的回退（见上），待修。
- issue #37、#38、#39 的提交已落盘，issue 仍未关闭、也没有关闭评论。

### 写出路径回退的修复（issue #45 的收尾审查）

issue #45 查出的回退在收尾审查里修掉。`src/core/bytes.cpp` 的 `u2_put`、`u4_put`、`u8_put` 不再经 `bytes_put` 做区间插入，改回对 `fn_store_le` 转出的字节数组逐字节 `push_back`；`bytes_put` 留给整段的追加，调用它的都是整块缓冲。库代码只动这一个文件的这三个函数。

#### 证据

- 基准。绑定性能核，20 轮交错、顺序每轮轮换。issue #20 的提交（`4d4de708`，回退之前）编出的程序两份副本：kFull 中位数 3.99 与 3.98 ms，最小 3.86 与 3.84；修之前（`88637ea7`）5.31 ms，另一份副本 5.32；修之后 4.03 ms，最小 3.93。kFastWrite 依次是 3.88、3.88、5.22、3.95。修后比回退之前慢 0.9% 到 1.7%，在 5% 线以内；比修之前快 24%。五种程序的产物字节相同。修后的程序单独再跑 11 轮：kFull 4.05–4.18 ms、kFastWrite 3.89–4.00 ms，之比 1.02–1.05×，已回填 README。
- 读路径不受影响。修前修后的 `xls_bench_xlsx.exe` 交错 14 轮：xlsx 的 dense、sst、sparse、rich 与 xls 的 dense、rich 各格 full 总耗的中位数之差在 −2% 到 +1% 之间。xls sst L 是逐轮分两簇的格子：14 轮里修前 5 次落快峰（48.7–51.0 ms）、修后 2 次（50.2–50.6 ms），慢峰都是 53–59 ms，最小值相差 3%；这条路径上的函数逐指令相同，地址也没有移动（xls 的目标文件在链接顺序上排在 core 之前，core 的代码量变化不影响它），按约定不判为回退。
- 行为对拍。三编排各 34 项共 102 项，99 项逐字节相同，不同的是三个编排各自的 `bench_save`，只有耗时数字不同；七条交叉对拍脚本在三个编排的 ctest 里各跑一遍，全部通过。
- 函数级反汇编对比。库代码只有五个函数变了：`u2_put`（15 条指令变成 55 条）、`u4_put`（16 变 97）、`u8_put`（15 变 192）、内联了 `u8_put` 的 `f8_put`（14 变 178）与 `u16s_put`（40 变 68），都在 `bytes.cpp`。可执行文件里的其余差异落在 Botan、zlib 与 libc++ 的函数上，指令数相同，只是工具没有规范化掉的地址常量，来自 `bytes.cpp` 代码量变化后的平移。
- 构建。三编排清空重编（各 160 步）零告警；ctest 198/198 全绿 ×3，无消毒器输出。

#### 经验

- 约定小改也会碰到热路径。「改用 std 原语」一类的票要先列出被改的助手函数都有哪些调用方、在不在热路径上；容器的一次性区间插入不能放进按 2 个字节调用一次的循环里。
- 行为对拍把耗时数字当作必然不同的项去掉再比是对的，但基准程序的读数本身也要有人看：`bench_save` 的读数从 issue #26 起就没有进过任何一张表，也没有人拿它和改前对过。

### 收尾审查（整批验收）

issue #45 关闭之后对整批做一次两轴验收。固定点是批次起点 `4e241f3`：本地 `main` 已指向 issue #37 的提交（`dc7bb83c`），按 `main` 比会漏掉 issue #12–#37。范围是整批提交落在首方代码上的终态（`src` 除 `third_party` 32 个文件、`Test` 31 个、`Script` 10 个）；改名各票（issue #39–#44）已有反汇编与 token 比对证明等价，不重读。按要求没有开子代理，两个轴在主上下文里分开做、分开记。审查查出两处要改的：写出路径的回退（见上一节）与下面标准轴的第一条，各一个提交。

#### 标准轴

规范源是 `cpp26.md`、`ARCHITECTURE.md` 的「命名前缀扩展」与 GLOSSARY 的回避词。

**硬违规 1 条（已修）**

- 数据成员没有初始化式。`cpp26.md`「格式·变量初始化」：函数或类内定义的变量必须初始化，统一使用花括号。`src/formula/formula.cppm` 的 `FuncDef`（`u2_index`、`u2_min`、`u2_max`）、`src/formula/emit.cpp` 的 `Frame`（`u4_node`、`u4_step`）、`Test/case_xls_read.cpp` 的 `WantCol`（5 个成员），共 10 个。它们都在聚合初始化时给全了值，没有未初始化读取；issue #39–#43 的「花括号初始化」只覆盖了局部变量与类类型的成员，标量成员漏了。本次补上，三个类型仍是聚合体。

**核对成立的**（脚本扫全部首方代码）：代码文件无注释；无 `try`/`catch`/`throw`；无 `shared_ptr`；无 `using namespace`；无 C 风格与函数式转换；无 `to_string`、`stoi`、`cout`；库内无 libc 缓冲调用；无函数指针、`assert`、`std::exit`、`.value()`；struct 没有成员函数（只有三个删除器的 `operator()` 与 `XmlCursor` 删除的拷贝操作）；无 `class` 与继承；`src` 下无首方头文件；诊断抑制只有 `Test/args.hpp` 一处；枚举值与命名空间作用域的常量全部是 `kCamelCase`；脚本没有 `assert`，缺第三方库时按 77 跳过。变量名对前缀表独立重跑了一遍（59 个翻译单元的 AST 分诊）：`src` 3178 处声明、`Test` 3589 处，缺前缀、前缀写错、`k` 用错、只有缩写的都是 0；判不出的只有结构化绑定（名字按表看都合规）与三个模板形参类型的变量（已登记待裁定）。`src/core/text.cpp` 的 `NOMINMAX` 与 `WIN32_LEAN_AND_MEAN` 两个宏在 ADR-0007 登记为无语言等价物。另用 32 个额外的告警旗标（`-Wshadow`、`-Wconversion`、`-Wconditional-uninitialized`、`-Wimplicit-fallthrough`、`-Wnull-dereference`、`-Wold-style-cast` 等）对 59 个翻译单元做语法检查：没有遮蔽、未初始化、掉落、空解引用一类的告警，3 处 `-Wold-style-cast` 出自 zlib 函数式宏的展开。

**判断项 9 条（都没有改）**

- Duplicated Code，五处：`src/formula/decode.cpp` 里引用旗标表达式 `(b_r_rel ? 0x8000 : 0) | (b_c_rel ? 0x4000 : 0) | col` 8 处同形，四个引用推入函数与五个区域推入函数同形；同文件的 `fn_need`、`fn_u1_next`、`fn_u2_next`、`fn_f8_next` 与四个 `*_extra` 只差游标字段；UTF-16 转 UTF-8 的解码循环三份（`core/text.cpp`、`formula/decode.cpp`、`xls/reader_stream.cpp`）；`src/ole` 的 `ole.cpp` 与 `cfb.cpp` 各定义一遍的 6 个 CFB 常量（同模块的两个实现单元，可以提到接口单元的非导出段）；`core/crypt.cpp` 与 `xls/writer.cpp` 另定义的 `kU2RecBof`、`kU2RecEof`、`kU2RecBoundsheet`，而 `core::Record` 已有这三个值。
- Data Clumps：`RpnReader` 的 `sp_rpn` 加 `st_pos`、`sp_extra` 加 `st_extra` 两对总是同行。
- Repeated Switches：`src/formula/parse.cpp` 的四个优先级爬升层函数（`fn_parse_concat`、`fn_parse_add`、`fn_parse_term`、`fn_parse_cmp`）同形，可以改成表驱动，可读性是取舍。
- 跨模块的两张错误码文本表（公式与 xlsx，差一个 `#GETTING_DATA`）与没有读写的 `SeqStream::vec_part`，issue #36 已提请裁定。
- 库里 26 处隐式的窄化转换（`src/xls/writer.cpp` 13 处、`src/formula/decode.cpp` 10 处、`src/xls/reader_sheet.cpp` 2 处、`src/core/ooxml_crypt.cpp` 1 处），都在校验门的保护下，补上显式 `static_cast` 只是整洁问题。

超长函数：库内只有 `parse_worksheet`（221 行）不短于 150 行，是 issue #33 记录在案的例外。

#### 规格轴

规格源是 issue #11 与 36 张子票（issue #12–#46）。

**没有要求的行为变化 2 条**

- issue #26 让 xls 写出慢了 36%。票面要求「小端读写、后缀判断、十六进制取值的行为与改前逐字节一致」，字节确实一致，但定宽写助手改走 `vector` 的区间插入之后，`xls_bench_save` 的 kFull 由 4.0 ms 变成 5.3–5.6 ms。issue #45 查出，本次修掉。
- `SeqStream::vec_part` 没有读写，只为不动二进制布局而保留（issue #36 已提请裁定）。

**缺失或部分完成 4 条**（都在对应 issue 的关闭评论里标出，等裁定）

- issue #36：「打开与写出入口每种来源各一个函数，默认参数为模式与密码；既有调用点无需改动」——写出入口是 6 个（密码形参不能带默认值），xls 读入口有 2 处测试调用点插了显式的模式实参。
- issue #31：「仓库内不再有首方 .hpp」——以 `src` 为界，`Test` 下的 `args.hpp`、`xml_fixtures.hpp` 仍在，并入 issue #37 待裁定。
- issue #33：「超长函数…拆开」——`parse_worksheet` 的九个热分支保持就地展开。
- issue #43：「夹具里的记录号等魔数有具名定义，不再散落」——记录号与 BOF 字段已集中，BOF 之外的记录体字段值、zip 签名、XML 片段仍是字面量。

**看起来落实了但结果不对的 1 条**：即上面的 issue #26。

**逐项核对成立的**：「三编排零告警，ctest 全绿」36 张票全部成立（收尾时三编排各 160 步、198/198 全绿 ×3）；issue #36 的「全仓无零调用方的函数」成立（库内 412 个函数名逐一有调用点）；issue #38 的 `cpp26.md` 未被改动（文件修改时间是 2026-12-06 00:04，早于票 27–33）；issue #31 的硬化编排模块 BMI 带 `-fstack-protector-strong`；issue #40–#44 的「变量名符合前缀表」与「常量命名统一」经独立重跑成立。其余各条（行为修复的红绿、与三方库的对拍）以各 issue 关闭时的证据和今天仍在跑的 188 个用例、七条交叉对拍为准，没有逐条重做。

**两轴小结**：标准轴硬违规 1 条（已修）、判断项 9 条，最重的是 10 个数据成员没有初始化式；规格轴未要求的变化 2 条、缺失或部分完成 4 条、落实有误 1 条，最重的是 issue #26 的写出回退。

#### 本次修订的验证

- 三个文件各改一处类型定义，补上默认成员初始化式。三编排清空重编（各 160 步）零告警，ctest 198/198 全绿 ×3，无消毒器输出。
- 行为对拍：三编排各 34 项共 102 项，99 项逐字节相同，不同的是各编排的 `bench_save`，只有耗时数字不同。
- 函数级反汇编对比：`xls_unit` 与 `xls_bench_xlsx` 在三个编排里全部函数逐指令相同（基线 3038 个与 979 个，ASan 4166 个与 1726 个，硬化 3065 个与 998 个），补初始化式没有改动任何指令，所以没有跑基准。

#### 范围外发现与未尽事项

- 判断项列出的同构代码都没有改：它们是跨函数、跨模块的结构取舍，改动面不小，留待另开票。
- issue #37、#38、#39 的提交已落盘，issue 仍未关闭、也没有关闭评论；规格轴的 4 条「缺失或部分完成」里有三条在等它们的裁定。

## 第二十四轮（2026-12-12）——只读模式批（map #8）

map #8 的三张票：研究票 issue #9 用一次性原型裁决结构，实施票 issue #10 落公共面，map 本身记验收轴。起点是两轴审查修复批的末端 `07b86dc4`。先关掉了上一批遗留的三张已落盘未关闭的票（issue #37、#38、#39）与总览 issue #11。

### 只读模式：研究裁决与公共面实施（issue #8、#9、#10）

#### 研究裁决（issue #9）

原型是仓库之外的一次性导出件（不入库）：`07b86dc4` 之上加一个实现单元与基准程序的几档只读列，`4e241f3` 原样另编一份作基线。三个程序按拉丁方顺序交错运行 24 轮，每个进程在挂起状态创建、钉到逻辑处理器 0 之后恢复，每项「预热 1 轮、取 3 轮最小值」。门的读数（L 档，中位数，括号内是对 `4e241f3` 完整管线的变化）：dense——完整管线 127.8 ms、顺序流式 81.8（−36.0%）、只读·暂存加预留 82.7（−35.3%）；sst——完整管线 280.3 ms、顺序流式 218.5（−22.1%）、只读·暂存加预留 216.1（−22.9%）。同一程序内比，只读对完整管线是 dense −36.8%、sst −26.0%，顺序流式是 −37.5% 与 −25.2%，两者相差不到 1 个百分点：绕开网格的收益顺序流式已经拿到了，只读模式新增的是稳定视图与零间接调用的回调，不是速度。rich 只有 −3.2%（共享串预载占八成以上，两条无网格路径都要付），sparse −98.9%。

内存峰值（提交峰值，L 档，MB）：完整管线 152.3 / 241.2 / 32.9 / 19.9（dense / sst / sparse / rich），顺序流式 24.3 / 68.1 / 0.7 / 19.9，只读·暂存 62.8 / 97.5 / 0.7 / 19.9，暂存加常驻全部解压部件 73.4 / 127.4 / 0.7 / 20.7，共享串视图 62.7 / 88.7 / 0.7 / 24.7。只读模式的峰值是完整管线的 1/2.4 到 1/2.5；稳定视图不需要常驻解压部件（多占 10.6 到 29.9 MB 而没有任何视图指向它们）。回退的代价（末行挪到最前的最坏情况）：dense 231 ms 对干净变体 88 ms，sst 537 ms 对 223 ms。乱序与重复坐标的检测开销在噪声内（同一轮配对 +0.4%）。

研究查出的、map 与票面没有写到的事有三条，都进了实施：直吐途中检出乱序时已经交付的格子收不回来，要做到与完整管线逐项一致只能每表暂存（比纯直吐慢 1% 到 4%，预留容量时）；回退的触发面比票面列的宽（合并区、共享公式与若干畸形结构）；只读模式相对顺序流式的增量不在速度上。

测量驱动出过两处错，由复核数据文件的子代理查出并改正：汇总脚本的正则在等号后只允许一个空格，计时总量全部匹配不上，第一版数据文件里的数字全部出自子代理的独立解析；内存一节的捕获组编号错了一位，最初报出的「提交峰值」其实是工作集峰值。issue #9 结论评论里的数字取自改正后按字段名逐行核对过的原始输出。另有一处知情项：计时进行期间主代理在同一台机器上改正式仓库的文件，与第 2 到 4 轮的几个高端离群值时间重合，中位数不受影响，24 个序列没有一个是两簇。

#### 落脚点

新增实现单元 `src/xlsx/readonly.cpp`（约 200 行）；`seq.cpp` 净减（工作簿清点搬走后只剩标志位、空行修正与取表时的过滤）；`reader_common.cpp` 接收搬来的清点并提成 `fn_book_parts`；接口单元 `xlsx.cppm` 加三个类型、四个入口与函数模板 `readonly_consume`；`CMakeLists.txt` 加一行源文件。结构取舍记在 ADR-0009，GLOSSARY 的「只读模式」词条按裁决改写，ARCHITECTURE 的目录树与缩写表同步。

#### 双路径与回退标志

只读模式的直吐路径直接驱动 `seq_sheet_next` 与 `seq_cell_next`。顺序流式的读取器遇到自己的结果与完整管线不同的结构时在流状态上置一个标志，只读模式据此回退，顺序流式自己不读它。这张标志清单是把两条读路径的取值代码逐分支对读得出的：`<f t="shared">`、同一格里第二个 `<v>`/`<is>`/`<f>`、`<v>` 配 `inlineStr`、`<is>` 配 `inlineStr` 以外的类型、带 `s`/`str`/`inlineStr`/`b`/`e` 类型却没有取值子元素、`sheetData` 之外的行、嵌套的行或嵌套的 `sheetData`、行之外的格、`sheetData` 之前的合并区；`</sheetData>` 之后的内容由只读模式接着步进，遇到合并区或第二个 `sheetData`、或任何 XML 错误即回退。清单里每一条都有与完整管线的对拍用例，变异检验确认拿掉标志用例就转红。

#### 顺序流式的三处改动

- **空行上的行号缺陷**。扫描器对空元素不发结束事件，顺序流式原先只在行的结束事件上推进行号，`<row r="5" customHeight="1"/>` 这种只有格式、没有格子的合法行之后，不带 `r` 的行整体差一行。只读模式最初把空行也列进回退标志，规格轴复核指出这会让任何含空行的表（真实 Excel 文件里很常见）整表退回完整管线。改为在顺序流式的行处理里对空行直接推进行号。用例 `xlsx_seq_empty_row` 在改前失败（`want row 5 value 1, seq got row 4`）、改后通过。
- **嵌套的 `sheetData`**。嵌套判断放在空元素判断之前——空的嵌套 `<sheetData/>` 会让顺序流式直接当作表结束，外层后面的行被漏掉。这一处是终态变异检验的幸存者暴露的，用例 `nested_empty_sheet_data` 在改前失败（`cells 2 vs 1`）、改后通过。
- **工作簿清点与过滤**。内容类型、工作簿、关系三个部件的清点从顺序流式的打开流程提成三条读路径共用的 `fn_book_parts`，三个部件的处理逐字不变；「是否为内容类型声明的工作表」随流状态保存，`seq_sheet_next` 取表时跳过非工作表（过滤从打开时挪到取表时，行为不变）。`fn_seq_init`、`fn_seq_open` 与三个公开入口相对改前逐字未动。

#### 测试与变异检验

新增 8 个只读用例（`Test/case_xlsx_readonly.cpp`）与 1 个顺序流式用例；`bench_corpus` 的对拍扩成 eFull×只读模式逐值一致（四形态 × S、M 两档，逐格比坐标、类型、数值、布尔、错误、XF、文本、公式与 `b_text`），另加两条性能守门。用例 188 → 197，ctest 198 → 207。

对拍用例是一张形态表（`xlsx_readonly_parity`），每个形态只认「与 eFull 逐项一致」：格子的坐标、类型、数值、XF、错误码、三个布尔、文本与公式，错误时错误码与消息，外加视图在后续各表解析完之后仍然有效。按票面的 Testing Decisions，对拍不认「走了哪条路」——最初对拍表逐形态断言了回退次数，规格轴复核指出这与票面不符，已去掉。保留的唯一例外在 `bench_corpus`：干净语料零回退，以及一张先回退后干净的两表工作簿恰好回退一次。理由是回退与否只影响性能不影响结果，不钉住的话「全部回退」这种让功能形同虚设的回退没有任何用例会报。

变异检验共五轮，工具临时、不入库。每个变异体写入后读回核对，构建后确认可执行文件的时间戳前进，构建失败判无效而不是幸存。

- 第一轮（17 个，杀 11）：查出回退路径漏填字符串结果公式的 `b_text`（真漏洞，补用例）；查出一条用例同时触发了两道防线、拿掉其中一道仍然回退（改成只触发一道）；查出顺序流式「跳过图表工作表」的既有行为没有任何用例钉住（补断言）；一个变异体括号没配平、编译失败（判无效）。
- 第二轮（33 个，杀 30）：余 3 个是预期中的等价体。
- 终态第一遍（35 个，杀 29）：6 个幸存者里 3 个是等价体，另外 3 个各查到底——嵌套的空 `<sheetData/>` 是真缺口（见上）；`nested_sheet_data` 用例的 XML 漏了一个 `</row>`，两条路径都在扫描器层面以同一个错误告终，用例什么都没测到；合并区用例的锚点格本来就存在、完整管线不多出格子，对拍自然通过。三处都已修。
- 终态（36 个，杀 33）：3 个幸存者都是等价体——逐格查标志只决定提前中止（表尾那一查兜住）、去掉预留容量只影响性能、非工作表也走直吐时顺序流式的读取器必然出错而回退。

#### 两轴复核的处置

固定点 `HEAD`（`07b86dc4`），规格 issue #10 与 map #8，两个子代理各带全新上下文。

标准轴报硬违规 4 条、ADR 与代码不符 2 处、判断题 6 条。已改：接口单元里两处声明的形参名没跟着定义改（`book_state`/`cur_state`、`parts_target`）；`RoCase` 的四个成员没有初始化式；ADR 里类型清单漏了 `e`；ADR 里「`fn_book_parts` 没有调用 `fn_root`」不属实（工作簿与关系两个部件调了，只差内容类型部件一次），与完整管线真正有出入的只有「内容类型部件无根元素且零表」这一种包；`readonly_consume` 缺 `[[nodiscard]]`；`RoWant` 用 `int` 存枚举；测试里两份 `fn_open_same` 合一并改成直接断言错误码；函数模板定义在接口单元的例外同步到 ARCHITECTURE 与 ADR-0006。判断题里的 Data Clumps（表清点三元组经布尔入、向量出的参数对）采纳了：标志放进 `SeqStream`、`fn_seq_open` 回到原来的两个参数，只读模式的三个入口直接转调 `seq_open_*`，打开入口的第三份样板随之消失。撤回一条：GLOSSARY 回避词里的「直吐」是主代理自己加的，而原词条、map 与票面通篇用这个词，已撤掉。未改、记录在案的：`seq.cpp` 与 `SeqStream` 为只读模式而多出的成员（ADR-0009 记了取舍）；`Cell` 与 `SeqCell` 的字段映射在四处（库里的回退路径一处、测试三处）。

规格轴报缺失 3 条、范围蔓延 3 条、疑似做错 4 条。已改：ADR-0009 补「xlsx 读侧四个面的分工」与「读侧两种格式共享同一 Workbook 数据模型」的边界，README 与 GLOSSARY 的对应表述加注；CRC 校验的裁决记进 ADR（保留）；`case_corpus` 的逐值对拍补 `b_text`；对拍用例不再断言路径；`xlsx_readonly_errors` 的基准改成 eFull（坏容器的错误码与消息与完整管线比）；空行与嵌套 `sheetData` 两处见上；ADR 里「都是畸形文件才会出现的」不属实一句按空行的处置改写；「另开票处理」改成「登记备查」。看着是有意的、照报不改的：提前终止只到表一级（合 #9 裁决）；取值借用顺序流式的读取器而不是完整管线的取值代码。提请裁定的各条见本节末。

#### 行为对拍与构建

改前的可执行文件取自 `07b86dc4` 在仓库之外的完整构建，改后取自基线编排；两侧用同一份脚本采集后比对，215 项全部一致：188 个既有用例逐个的标准输出、标准错误、退出码与遗留临时文件；示例程序的三个明文产物与 xlsx 产物的 sha256；带随机盐的加密产物的解密转储；`Test/files` 六个夹具与三个产物的 18 份转储（默认与快速两种模式）；模糊扫描的输入数与切点数；三个基准程序的输出（去掉计时数字后，`xls_bench_xlsx` 另去掉新增的只读两行）。用例清单 188 → 197，多出的正是 9 条新用例，没有少的。顺序流式在空行之后的行号与改前不同是本票的修正，既有用例没有触及这种输入。

三编排各做一次清空重编（各 164 步），零告警；ctest 207/207 全绿 ×3（基线 15.50s / ASan 65.64s / 硬化 15.45s），无消毒器输出。改前的可执行文件取自 `07b86dc4` 在仓库之外的完整构建，改后取自基线编排。

#### 性能对比

绑定性能核，改前程序的两份标签（`07b86dc4` 编出的 `xls_bench_xlsx`，记 A1、A2）与改后程序（记 B）三方交错、按拉丁方轮换先后，24 轮；每项「预热 1 轮、取 3 轮最小值」。本票触动顺序流式的热路径（逐格的子元素循环里多了几处标志判断、行开始处多两处判断），`SeqStream` 也多了成员、基准程序的代码布局随之变化。机器状态对照（末尾的 agile KDF 计时）三个程序的中位数是 20.0、19.9、20.3 ms，同一段代码，无漂移。

中位数（毫秒，A1 / A2 / B）：dense L 的完整管线 139.6 / 139.3 / 138.7、顺序流式 84.0 / 84.2 / 84.0；sst L 299.9 / 303.4 / 304.1 与 217.2 / 220.9 / 218.9；rich L 79.2 / 79.1 / 78.3 与 75.9 / 75.8 / 75.1；sparse L 的完整管线 9.8 / 9.9 / 9.7。没有一格改后比两份改前标签的中位数都慢 5% 以上：最大的是 sst L 的完整管线对 A1 的 +1.4%（对 A2 是 +0.2%），dense M 的顺序流式对 A1 是 +3.0%（对 A2 是 +0.2%）。同一轮内配对（改后对两份改前标签的均值）的中位数：dense L 的完整管线 −0.3%、顺序流式 −1.1%；sst L +0.6% 与 +0.5%；rich L +0.4% 与 +0.6%。同程序对照（A2 对 A1）的逐轮散布与改后对改前的散布是同一量级（dense L 的完整管线：对照 −6.1% 到 +4.6%，改后对改前 −6.8% 到 +5.5%）。L 档四格的 24 个读数都集中（相邻读数的最大间隙不超过中位数的 3.0%），没有多峰格。

改后程序内部，只读模式（每表暂存加预留容量，打开加把全部格子交给回调）对同一程序的完整管线，同一轮内配对：dense L −35.7%（逐轮 −37.8% 到 −33.9%）、sst L −24.6%（−28.2% 到 −20.5%）、sparse L −99.0%、rich L −3.3%；对顺序流式慢 5.6%（+1.3% 到 +9.0%）、3.9%（+1.3% 到 +8.1%）、0% 与 0.3%，多出的是每表暂存的那层记录。rich L 上没有收益，因为两条无网格路径的 open 阶段都要预载共享串（占各自的 84% 到 88%）。

README 的 xlsx 基准表按同一份改后程序重测回填（11 次，每格取 full 总耗居中的那一次运行），扩「只读模式总耗」与「full/只读」两列；L 档的 full/只读 是 dense 1.53×、sst 1.33×、sparse 101×、rich 1.03×。与 2026-12-11 的表相比各格偏高 2% 到 9%，是两次测量之日的机器状态，不是程序变慢。xls 侧的代码本票未动，xls 表没有重测。

#### 提请裁定（都没有再改）

- 交付模型取「每表暂存加预留容量」而不是纯直吐：提前终止的粒度是表，需要逐格提前终止用顺序流式。
- 含共享公式或合并区的表走完整管线。这是只读模式在真实 Excel 文件上收益受限的主要来源；要不要让直吐路径自己处理这两样。
- 直吐路径的取值借用顺序流式的读取器；票面写的是复用完整管线的解析。
- 对拍用例不认路径，`bench_corpus` 留两条性能守门作为唯一的例外。
- 票面外的公共面：`readonly_open_owned`（基准程序移交所有权要用）、`readonly_sheet_next` 与 `ReadOnlyCursor`（不走模板的游标形态，也是去掉接口单元里那个函数模板的退路）、同一句柄可反复遍历、`ReadOnlyBook` 与 `ReadOnlyCursor` 的成员全公开、`ReadOnlyCursor::st_fallbacks`（只供两条性能守门与诊断读）。
- 格子载荷用现成的 `SeqCell`，没有另立票面说的 `ROCell`。
- 顺序流式既有行为的改动两处：空行之后的行号（修正）；其余输入不变。`SeqStream` 多三个布尔成员与一个向量。
- 函数模板 `readonly_consume` 的定义落在接口单元，是 ADR-0006 的一处例外。
- 打开阶段的错误面：零表工作簿报 `kParse`「xlsx: no sheets」，与完整管线相同、比顺序流式严；内容类型部件无根元素且零表的包上只读模式与完整管线的消息不同。
- 共享串直接视图进常驻的共享串部件没有做（sst 快 7.8 个百分点，rich 的峰值多四分之一）。
- map #8 与 issue #10 的票面原文没有改写，其中「一遍回调直吐」「arena 持有全部解压部件」两处已与实现不符，出入记在 issue 的关闭评论里。
- 串仓只增不删：内联串与公式文本多的表，每遍历一次追加一份。
- GLOSSARY 的「只读模式」词条按裁决改写了定义（去掉「结构换挡…候选由研究票裁决」的未定语，写明每表暂存、回退与三个面的区别）。

#### 范围外发现与未尽事项

- 打开入口的三件套有了第三份（`readonly_open_*` 各转调 `seq_open_*`，与 xls、xlsx 两族的入口同一形态）。
- 顺序流式在畸形输入上与完整管线的分歧（标志清单里的那些）依然存在于顺序流式自己的结果里，只读模式靠回退避开；顺序流式要不要向完整管线对齐是另一张票的事。
- 顺序流式每格把 `t` 属性拷进一个 `std::string`（`fn_seq_read_cell` 的 `str_type`），是既有写法。
- 暂存容量按部件大小估计，部件很大而格子很少的表会多占内存（上限约 64 MB）。
- README 基准表的 xls 四行是 2026-12-11 的读数，本票没有重测。
- 测量驱动的两处错（正则空白、内存捕获组）与旧版变异脚本的备份目录被复用一事，都是一次性工具的毛病，工具不入库；经验是测量脚本先拿已知答案的样本对一遍，变异脚本的备份目录每次新建并先核对版本标记。

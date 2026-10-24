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

11. **[CRITICAL] BIFF8 压缩串误按码页解码（第三轮 #5 方向性错误）**：#5 把 BIFF8（fHighByte=0）压缩串也改成按 `wb.u2_codepage` 解码（cp1252 查表），并新增回归用例锁定。实证 xlrd 2.0.2 对 BIFF8 压缩串**恒 Latin-1**（`biffh.py` `unpack_unicode`/`unpack_unicode_update_pos` 8-bit 分支硬编码 `latin_1`，注释明言压缩串按 Latin-1 读），码页仅作用于 BIFF5 `unpack_string`（`book.py`）；[MS-XLS] 压缩串语义同为零扩展 UCS-2（不按 ANSI 码页）。#5 引据「xlrd 默认 cp1252」系误读（那是 BIFF5 且需 CODEPAGE 显式声明时的行为）。触发：BIFF8 文件（默认码页）压缩串含 0x80–0x9F 字节——探针文件实证同一文件 sheet 名本库 U+20AC vs **xlrd U+0080**、SST 串 0x92 本库 U+2019 vs **xlrd U+0092**，与 ADR-009 1:1 硬门槛直接冲突，且与 ADR-033 自述矛盾（#5 改码背离了 ADR-033 的正确表述）。修复：`read_xl_string` 去 `u2_codepage` 参数、8-bit 分支改 `latin1_push`（SST 仅存在于 BIFF8）；BOUNDSHEET/FONT/FORMAT/LABEL/STRING 五处 BIFF8 8-bit 分支改 `decode_latin1_span`；BIFF5 分支维持码页语义不动。回归用例 `sst_cp1252_compressed` 更名 `biff8_latin1_compressed` 并翻正期望（0x80 → U+0080、0x92 → U+0092）。修复后探针复验：sheet 名与 A1 单元格内容与 xlrd 逐码位一致。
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

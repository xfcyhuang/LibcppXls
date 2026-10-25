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

## 第九轮（2026-10-24）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2847 行），对照 `../cpp26.md` 规范，重点为 b4a2089 快速保存增量（`writer/biff.cpp` 单缓冲直写与尺寸预算、`writer/cfb.cpp` 流所有权接管与总扇区预算、`core/text.cpp` `encode_utf16_to` 复用编码）。契约推断 + 14 维度扫描 + 边界穷举产出 **0 新增问题**。

关键核验点：

- **单缓冲回填正确性**（`write_workbook_bytes`）：`vec_positions` 先记值后追加（值拷贝非引用，中途 vector 扩容无悬垂）；`serialize_sheet` 任意校验失败（倒挂合并/列越界/内联串超长）整缓冲丢弃，无半成品逃逸；globals 定长公式 448 + Σ(12+2·码元) 与 `serialize_globals` 逐项算术核验一致（BOF 8 + WINDOW1 22 + FONT 30 + XF 16×24=384 + EOF 4 = 448），运行时不变量守卫兜底。
- **`eFastWrite` 契约**：跳过逐项校验、乱序报 `kInvalid`、已序去重末胜与 `eFull` 字节一致——均为 ADR-040 既定设计并由 `write_fast_parity`/`write_fast_unsorted`/`write_fast_no_validate` 用例锁定，按基线规则不再报；fast 模式下 col>255、串超 4107 等非法输入落盘属「调用方保证」契约面。
- **尺寸预算**：`st_est` 不含 ROW 记录（每行 20 字节），最多低估 20×行数触发一次倍增扩容，正确性无影响、性能不显著，不报；merge 记录开销 6/条与 8/区间精确；label 实际 13+2n ≤ 预算 20+2×UTF-8 字节数。
- **`build_cfb`**：`kst_total` 预算逐项精确（头 512 + dir + miniFAT + store + DIFAT + FAT）；扇区不动点循环单调有界必收敛；mini 路径 root start/size、mini 单元链 0→…→END 覆盖全部 store×8 单元、0 字节流（kst_mini_units=1）自洽；`dir_entry` 名区 (n+1)×2 ≤ 64 由入口 1–31 单元校验保证（#14 修复态）；头偏移 60/64（#8 修复态）复核。
- **reader/core 复核**：`u*_at` 全调用点边界、MULRK/MULBLANK `kst_off+6 > sp.size()-2` 上界式恒真核验、延迟行归并与 `fn_find` 语义（#15/#16/#16 修复态）不变、SST CONTINUE 链推进、`fat_chain` 环路上限、`sector_span` u64 偏移无溢出、`cell_text` 48 字节 to_chars 缓冲充足。
- **边界穷举**：空表/单格/同坐标重复（末胜）/乱序（full 回落 stable_sort）/col=255 与 65535/0-4095-4096 CFB 阈值/1027 拆分边界/4107 串上限（体 8223 < 8228）/31 单元名/255 表/DIFAT 不动点（109+127 布局）/first>last MULRK 零迭代——除上述两项不报项外全部通过。
- **规范符合性**：`import std;`、代码文件无注释、无 try/catch、命名转换、`[[nodiscard]]` 全覆盖、`to_chars` 选型、无函数指针、无裸 new/delete 均合规；既有基线立场（`OutBytes` 成员函数、`eFull/eFastWrite` 枚举值、局部变量前缀）维持不阻塞。

验证：基线编排重建 ctest 68/68 全绿（本机复跑）。上轮（第八轮修复后）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 0 MAJOR / 0 MINOR。**审查已收敛，可结束。**

## 第十轮（2026-10-25）

按 `code_review_plan.md` 四阶段全量复审 `src/`（17 文件，2835 行），对照 `../cpp26.md` 规范，重点为未提交的字体读写增量（ADR-041：`WriteFont`/`WriteCell::u2_font`、`FontInfo` 扩字段、`cell_font`、FONT 全字段序列化、XF `max(16,N)`/`ifnt=min(i,N-1)`、globals 尺寸公式改式）。契约推断 + 14 维度扫描 + 边界穷举产出 **1 MINOR**。

18. **[MINOR] 字体表无数量上限，XF ifnt u16 回绕（`writer/biff.cpp` serialize_globals）**：`vec_fonts.size()` 无上限校验（表数有 255 上限、表名有 31 单元上限，字体仅校验名字 ≤255 单元与格索引越界）。`xf.u2(static_cast<u16>(std::min(st_x, kst_fonts - 1)))` 在 N > 65536 时 ifnt 回绕。探针实证：70000 字体经 `write_workbook_bytes`（eFull）成功写出 3930112 字节文件（无任何报错），读回 `vec_xfs.size()=70000`，`xf[65536].u2_font=0`（应 65536）、`xf[69999].u2_font=4463`——自产文件 XF 表映射错误字体，自读自洽掩盖（同 #8 csectMiniFat 掩理），xlrd 同样读回绕值。触发：`wb.vec_fonts` 含 >65536 条（程序化构造，真实 Excel 远低于此——BIFF XF 实际上限 4096 量级，字体上限更低）。依据：维度 G 窄化回绕 + 契约（写出文件应自洽，`ifnt` 字段语义为字体索引）。最小修复（对齐 `kst_sheet_count_max` 先例）：

   ```cpp
   constexpr std::size_t kst_font_count_max = 4096;
   if (wb.vec_fonts.size() > kst_font_count_max) {
     return core::fail(core::ErrorCode::kInvalid, "too many fonts");
   }
   ```

   （入口 `write_workbook_bytes` 表数校验后；上限取 4096 或 65536 均封死回绕面，4096 顺带对齐 BIFF XF 实际容量。）

其余维度结论：生命周期/悬垂（`cell_font` 返回非拥有指针、生存期随 `wb`；`vec_final` 指针不跨 `vec_cells` 变更）、UB（ASan+UBSan 编排 74/74 含 70000 字体探针路径无异常；`u*_at` 全调用点边界）、所有权（无裸 new/delete）、容器失效（序列化期间 `ws.vec_cells`/`wb.vec_fonts` 只读）、并发（单线程）、异常安全（无 try/catch，bad_alloc 直传符合项目策略）、整数（`24*xf_count` 溢出需 2^59 字体不可达；字体名 cch u1 截断仅 `eFastWrite`，ADR-041 既定契约不报）、移动（`std::move(*res_font)` 检查后移动，正确）、浮点（无新路径）、字符串编码（宋体/charset 134 往返经 xlrd `font_list` 对拍；`encode_utf16` 代理对路径既有）、错误处理（`serialize_globals` 失败链完整传播、`[[nodiscard]]` 全覆盖）、模板/编译期、C++26 专项（无 execution/contracts/simd 使用）、性能（`font_rec_size` 与 `globals_size` 双调各重编码一次字体名，每次保存 O(名字节总数)×3，255 表量级可忽略，不报）均未发现问题。

增量逐项核验：空字体表默认路径与 ADR-038 字节一致（`default_font` 逐字段比对旧硬编码：200/0/0/0x0190/0/0/0/1/0/5/0x01/Arial，全部 70 既有用例回归兜底）；globals 公式 `34+24·max(16,N)+Σ(20+2·码元)+Σ(12+2·码元)` 与 `serialize_globals` 逐记录算术核验一致（BOF 8 + WINDOW1 22 + EOF 4 = 34，XF 体 20 + 头 4 = 24，FONT 体 16+2n + 头 4 = 20+2n，BOUNDSHEET 12+2n），运行时不变量守卫兜底；XF↔字体映射（N≤16 时 ifnt=min(i,N-1) 收敛末位、N>16 时一一对应）与单元格 ixfe=字体索引（`u2_font < N` 校验门控）经 `write_font_roundtrip`（N=3）/`write_font_many`（N=20）往返断言；`eFastWrite` 越界索引收敛末位（`write_font_fast_clamp`：u2_font=5/N=3 落 Calibri）属 ADR-041 契约；读侧 `FontInfo` 扩字段（`font_attrs` 用例：attr 0x003A/escapement 1/underline 2/family 3/charset 134）、`cell_font` 越级 nullptr、`eFastRead` 恒 nullptr 均有用例锁定；`sp.size() >= 14` 内层门在 `< 15` 外层门后恒真（死条件，零行为影响，纯风格不报）。

规范符合性复核（风格项，不入缺陷表）：维持既有基线立场（`OutBytes` 成员函数、`eFull/eFastWrite` 枚举值、局部变量前缀）；`import std;`、代码文件无注释、无 try/catch、命名转换、无函数指针、无裸 new/delete 均合规。

验证：三编排（基线 build / ASan+UBSan build-asan / 硬化 build-hard）ctest 74/74 全绿（70 单测 + unit_all + xlrd/synth/write 三对拍，含 `font_attrs`/`write_font_*` 六新用例），重编译零 warning；#18 以独立探针程序实证（修复应使 70000 字体报 `kInvalid`）。上轮（第九轮）新增 0，本轮新增 0 BLOCKER / 0 CRITICAL / 0 MAJOR / 1 MINOR。**审查已收敛，可结束。**

### 第十轮修复（同日）

18 修复：

- **#18 [MINOR] 字体表无上限致 ifnt 回绕**：`writer/biff.cpp` 新增 `kst_font_count_max = 4096`，`write_workbook_bytes` 在表数上限后同位校验 `wb.vec_fonts.size() > kst_font_count_max` 报 `kInvalid`（"too many fonts"，两模式同生效——回绕面与模式无关，故不落 `eFastWrite` 跳过域）；上限 4096 同时对齐 BIFF XF 实际容量（单元格 `u2_font` ≤ 4095 → ixfe ≤ 4095）。用例并入 `write_font_validation`（3+4094=4097 字体拒绝）。ADR-041 校验清单同步补「字体数 >4096」。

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

# LibcppXls 项目架构文档

> 本文档为本工程的项目架构基准文件，记录项目定位、术语约定与目录结构。
> **编码规范全量以 [`../cpp26.md`](../cpp26.md) 为唯一规范源，本文档不重复其内容。**
> 创建日期：2026-10-24。

## 一、项目概述

- **项目名称**：LibcppXls
- **项目性质**：新项目
- **项目定位**：基于 **C++26** 编写的 **Excel** 文件读写库
- **构建工具链**：llvm-mingw **Clang 23** + **CMake**（详见第五节）
- **编码规范**：统一参照 [`../cpp26.md`](../cpp26.md)（位于本项目上一级目录，即 `Z:\source_code\cpp26.md`），本项目不设附加或豁免条款

## 二、术语与拼写勘误

项目立项描述原文中存在以下拼写/用词问题，本工程统一按修正后的写法执行：

| 原文写法 | 修正写法 | 说明 |
|----------|----------|------|
| `src/third_part` | `src/third_party` | 英文「第三方」为 **third party**，目录名沿用业界惯例 `third_party`；`third_part` 属拼写截断错误。**此为准目录名，代码与脚本中不得出现 `third_part`** |
| 三方开源库 | 第三方开源库 | 中文规范用词为「第三方」，「三方」为口语省略 |
| src 文件下 | src 目录下 | src 是目录（文件夹），应称「目录」或「文件夹」 |
| c++26 / excel | C++26 / Excel | 专有名词大小写规范（C++ 标准、微软产品名） |

另：中文语句内标点统一使用全角逗号「，」，避免半角「,」与全角混用。

## 三、目录结构规范

- 源码统一放在 `src/` 目录下
- `src/` 的下级子目录**按照模块拆分**，一个模块一个子目录
- 第三方开源库统一放在 `src/third_party/` 目录下（注意拼写：`third_party`，见第二节勘误）
- 编译生成目录为 `Build/`，测试目录为 `Test/`，脚本及工具目录为 `Script/`

### 总体目录布局

```text
LibcppXls/
├── ARCHITECTURE.md        # 本架构文档
├── CMakeLists.txt         # 构建脚本（根）
├── src/                   # 全部源码（按模块拆分子目录）
│   ├── core/              # 公共基础：错误类型、单元格/坐标模型、字符串与编码转换、加密
│   ├── xls/               # .xls 读取与写出（OLE2/CFB + BIFF5/8）
│   ├── xlsx/              # .xlsx 读取（ZIP + OOXML：完整管线与顺序流式两套）
│   ├── ro/                # 统一只读门面（格式自动嗅探、类型化值、日期识别、行级惰性迭代）
│   ├── formula/           # 公式：RPN↔A1 文本编解码（读写共用）
│   └── third_party/       # 第三方开源库（Botan / zlib / libxml2 三份 vendored 副本）
├── Build/                 # 编译生成目录（CMake 构建输出，不入库）
├── Test/                  # 测试目录（单元测试与基准）
└── Script/                # 脚本及工具目录（Python 交叉对拍）
```

> 上述 `src/` 模块拆分为初始建议，随开发推进可在本文档同步修订；「`src/` 下按模块建子目录、第三方库进 `src/third_party/`、编译输出进 `Build/`、测试进 `Test/`、脚本工具进 `Script/`」为硬性约定。

## 四、编码规范

以 [`../cpp26.md`](../cpp26.md) 为唯一规范源，涵盖命名、格式、自由函数编码、RAII / 智能指针资源管理、强制转换 `_cast` 风格、错误处理（`std::expected` 等）、依赖选型（std → Boost → 自研）、标准库回退策略、注释禁令等全部细则。

本项目无附加、无豁免。标准库回退策略产生的每项回退决策记录于第七节 ADR。

## 五、构建工具链

- **编译链（定版）**：llvm-mingw **Clang 23**（UCRT 运行时），链接器 ld.lld；构建系统 **CMake**
- 满足 `../cpp26.md` 对编译器「Clang 21+」的最低要求；本机 `gcc.exe` 为 llvm-mingw 的 clang 壳，无真 GCC 可用，GCC 路线仅留 CI 待办
- 标准库以 `import std;` 引入，依赖 std.cppm 预编译 PCM（硬化编排下 std.pcm 须同享 `-fstack-protector-strong`）
- 编译/链接旗级（含 `-O2`、函数级裁剪、消毒器与硬化编排）以 `../cpp26.md` 为准，本文档不重复

## 六、测试标准

- **0 告警 0 错误**：全工程在全部旗级编排（基线 / 消毒器 / 硬化）下编译零 warning、零 error；任何测试失败即不通过
- 三编排构建：`cmake -B Build`（基线）、`cmake -B BuildAsan -DCPPXLS_ASAN=ON`、`cmake -B BuildHard -DCPPXLS_HARDENED=ON`；各自 `ctest` 全集通过
- **三方库交叉验证**：与 Python 生态（openpyxl / pandas 等）及其他三方 Excel 读写库对同一批用例文件做读写交叉比对
- **1:1 完全通过**：读取结果（单元格值、类型、合并单元格区间、公式等）与三方库逐项一致；写出的文件经三方库回读，内容 1:1 一致；任何一项不符即判不通过
- 上述为合并/发布硬性门槛

### 遗留缺口

- BIFF5 码页部分生效：`u2_codepage == 1252` 时按 WHATWG windows-1252 表解码 0x80–0x9F（无 CODEPAGE 记录时默认 0 即 Latin-1，与 xlrd 默认 `iso-8859-1` 一致，ADR-039），其余码页（cp936 / cp1251 / cp1250 等）仍按 Latin-1 回落，中文/西里尔文文件乱码；std 无码页转换能力，Boost.Locale 的 `from_utf/to_utf` 需编译 boost_locale+ICU（`./liboost/` 未构建），后续按需在 `decode_8bit_span` 增补码表分支（ADR-033）
- LABEL 跨 CONTINUE 已拼接（#32/#53）；FORMULA/SHRFMLA/ARRAY 的 rgce 跨 CONTINUE 已拼接（ADR-045，尾段取末 CONTINUE 余量），但 rgcb（ptgArray 常量数据）自身再跨 CONTINUE 仍降级（`22+cce+rgcb` 双溢出，现实文件罕见）
- 公式子集边界：读写仅覆盖 A1 引用与单表表达式；跨表引用（tRef3d/tArea3d，需 EXTERNHEET/SUPBOOK 解析）、定义名（tName/tNameX）、自然语言引用（tNLR）解码即整体降级（`opt_formula` 空、缓存值保留）；读侧已覆盖 tAttrChoose 跳表、ptgSpace 空格 token、ptgArray 数组常量（常量数据取自 rgce 后续记录尾段，数值/布尔/错误/空/字符串五型渲染为 `{…}` 文本，ADR-043）、冒号区链与空参数（`IF(A1,,B2)`、`A1:B2:C3` 往返字节稳定）、BIFF5 引用 token 四型（tRef/tArea 3/6 字节实际坐标 + tRefN/tAreaN 增量，ADR-045）、共享公式成员逐格相对平移与数组公式整域共享文本（ADR-045）；编码侧子集：交集运算符（空格 isect，解码产出 `A1 B2` 文本再编码报 `kInvalid`）与数组常量字面量 `{` 不支持（失败干净）；写出恒 tFuncVar 变参形态（Excel/LibreOffice/xlrd 均接受）、缓存结果恒数值（字符串结果公式写出后打开重算）、数组/共享公式不回写（回写场景每格独立展开为普通 FORMULA）；xlwt 以 tAttrSum 替代 SUM 函数调用的非规范写法按 attr 语义丢弃（显示为裸区域，值域不变）
- 写入管线首批限制（ADR-038，字体部分已由 ADR-041 解除）：仅 BIFF8 写出（BIFF5 只读）；字符串走内联 LABEL，UTF-16 码元数 > 4107（单记录体 8224 上界）报 `kInvalid`，SST 跨 CONTINUE 写出未实现；字体之外样式（对齐/边框/填充/数字格式）仍最小表（XF 零值、ifmt=0），ROW 记录恒 `ixfe=15`；合并覆盖区不物化 BLANK 格（MERGEDCELLS 记录本身控制渲染，覆盖区格无独立样式）。快速保存（ADR-040）`eFastWrite` 跳过逐项校验且要求单元格已按（行,列）升序，非法输入不报错直接落盘（同坐标覆盖与合并区间语义仍由读取端兜底）
- OLE 已知差异登记：小于 4096 字节却存于主 FAT 链的流（writer 违反 [MS-CFB]），本库按规范走 ministream 路径并报 `kParse`（minifat 无链即 `broken fat chain`）；xlrd 对此类违规文件宽容回退主链。规范正确性与 xlrd 兼容性二选一，取前者，不追改
- `Cell` 体 72 字节（`std::optional<std::string>` 40 + `u4_sst` 4 + ...），`opt_str` 与 `u4_sst` 并存属有意取舍：LABEL/RSTRING/公式串复制文本，LABELSST 只存索引共用 SST，避免重复字符串占内存；ADR-014 的稀疏行设计已消掉稠密网格内存问题，暂不为缩小结构体引入 variant 复杂度

## 七、架构决策记录

| 编号 | 决策 | 理由 |
|------|------|------|
| ADR-001 | 第三方库目录定名 `src/third_party` | 拼写勘误结论（第二节），业界通行写法 |
| ADR-002 | Excel 容器解包 / XML 解析依赖的第三方库未定 | 按 `../cpp26.md` 选型顺序评估后，在 `src/third_party/` 落位 |
| ADR-003 | 自研范围暂定为 Excel 领域模型（工作簿/工作表/单元格/样式） | std / Boost 均无 Excel 格式对应能力，属规范允许的自研范畴 |
| ADR-004 | 编译链定版 llvm-mingw Clang 23 + CMake（ld.lld / UCRT） | 与 `../cpp26.md` 工具链实测结论同源，旗级编排与 std.cppm 经验可直接复用 |
| ADR-005 | 编译/链接启用函数级裁剪与 `-O2` 优化 | 链接期裁除未引用函数/数据，最小化交付体积；规范已收录对应旗级 |
| ADR-006 | 自由函数编码，不使用 `class`；资源以 RAII / 智能指针管理 | 细则以 `../cpp26.md` 为准 |
| ADR-007 | 强制类型转换一律 `_cast` 风格 | 细则以 `../cpp26.md` 为准 |
| ADR-008 | 采行标准库回退策略 | 三级回退细则以 `../cpp26.md` 为准；具体回退项按下一条目续记 |
| ADR-009 | 测试标准：0 告警 0 错误 + 三方库交叉验证 1:1 通过 | 以 Python 等成熟生态为对拍基准，读写结果逐项 1:1 一致方可合并；细节见第六节 |
| ADR-010 | 标准库引入采用 `import std;`，PCM 由 CMake 预编译注入（`-fmodule-file=std=`） | 落实 `../cpp26.md` 「只用 `import std;`」；实测要点：std.cppm 预编译旗级必须与消费方完全一致，否则 PCM 拒载并回落文本包含引发 pragma 失衡报错 |
| ADR-011 | `.xls` 读取首期落地 `src/reader`（OLE2/CFB 容器 + BIFF5/8 全局与网格解析） | 自由函数 + 聚合 struct 形态；SST 跨 CONTINUE 状态机、RK/MULRK、FORMULA 结果、合并单元格已实现；样式细节（XF 完整字段、summary）留后续批次 |
| ADR-012 | UTF-16LE / Latin-1 到 UTF-8 的转换自研，集中于 `src/core/text.hpp` | std 无对应能力（`std::wstring_convert` 于 C++26 移除、`codecvt` 弃用）；Boost 有纯头组件 `boost::locale::conv::utf_to_utf`（`encoding_utf.hpp`），但其错误路径抛 `conversion_error`（与本项目禁异常规范冲突），且非法码元的 `skip` 语义为静默丢弃而非 U+FFFD 替换（与 xlrd/WHATWG 行为不一致），故不适用；自研约 60 行零依赖、代理对配对 + U+FFFD 兜底统一实现，供 OLE 目录名与 BIFF 字符串共用 |
| ADR-013 | 小端字节读取函数集中于 `src/core/bytes.hpp` | 消除 ole/biff 两处重复；字节循环写法对宿主端序安全 |
| ADR-014 | 工作表网格稀疏化：每行 `std::vector<Cell>` 按列号升序存储 | 稠密 65536×256 网格按 `sizeof(Cell)` 约 64 字节计约 1 GB，实际文件即触发；稀疏存储内存正比于实际单元格数 |
| ADR-015 | 单元测试 `Test/unit.cpp`（合成 BIFF/CFB 用例）入 CTest；交叉对拍脚本（xlrd、合成件）接入 `add_test`；CMake 增设 `CPPXLS_ASAN` / `CPPXLS_HARDENED` 编排预设 | 落实第六节三编排零告警门槛与 ADR-009 对拍标准；回归防线覆盖越界、恶意头、编码、稀疏网格等已修缺陷 |
| ADR-016 | FORMULA 特殊结果判定维持单判据（结果高 16 位 == 0xFFFF），与对拍基准 xlrd 一致 | 完整判据应为结果字节 6/12 双处 0xFFFF；单判据会把位模式 `0xFFFF…` 的合法 NaN 判为特殊结果，但 xlrd 2.0.2 同此行为，1:1 对拍优先 |
| ADR-017 | SST 跨 CONTINUE 读取修复：`src_get_u8` 换段后复查边界，1 字节 CONTINUE 体不再越界读相邻记录头（回归用例 `sst_continue_oob`） | 越界字节落在同一堆分配内部，ASan 与对拍均不可见，实证发生确定性数据污染（SST 读出记录头字节 `<`）；根因是 `src_advance` 置 `st_pos=1` 后调用方未复查段长 |
| ADR-018 | BIFF5 STRING（FORMULA 字符串结果）按无 flags 字节布局解码（回归用例 `biff5_formula_string`）；新增 DATEMODE(0x0022) 解析落地 `b_1904`（回归用例 `datemode`） | BIFF5 STRING 为 `cch(2)+字符`、无 BIFF8 的 grbit；原实现误把首字符当 flags 导致整串丢失。`b_1904` 原为死字段，1904 纪元文件（xlrd datemode=1）误报 false |
| ADR-019 | FAT 表加载后裁剪至文件实际扇区数 | 原表按 `fat_count×128` 项分配且仅校验扇区号小于表长：越界扇区在 `sector_span` 返回空后被 `concat_sectors` 静默跳过（目录流被截不报错）；裁剪后此类扇区显式报 `kParse`，FAT 内存从文件大小×4 字节量级收敛到实际扇区数×4 |
| ADR-020 | FORMULA 待续字符串改以（行,列）坐标存储并于使用时重查；文件读取统一 `core::read_file_bytes`；OLE 文件路径单拷贝（`vec_data` 移动入 `OleFile`）；`expected` 返回显式 `std::move` | 原 `Cell*` 跨记录保存，同行 `vec_cells` 再分配（resize/insert/emplace_back）即悬垂，畸形记录序可触发释放后写；重复的读文件助手与整文件双份拷贝一并消除 |
| ADR-021 | `bytes`/`text` 实现移入 `.cpp`（头文件仅声明，落实规范 §六）；硬化编排链接补 `-pie` 与 `--dynamicbase,--nxcompat`（规范 §一·五 MinGW 等价展开）；编译器门禁补 GCC 16+ 并拒 MSVC；交叉脚本显式 `encoding="utf-8"`、xlrd 缺失按退出码 77 SKIP | 规范「头文件仅放声明」「编译器 GCC 16+/Clang 21+」收口；`-fPIE` 编译不配 PIE 链接则旗级落空；`text=True` 默认按本地代码页解码 UTF-8 输出在非 ASCII 内容下必错 |
| ADR-022 | 豁免登记：`Test/synth.hpp` 头内实现与 `ByteBuilder` 成员函数（测试脚手架）、库内函数局部短名变量（`wb`/`ws`/`rec` 等）按现行保留 | 测试脚手架改自由函数族收益低、徒增构建接线；短名均限于单函数作用域，可读性优先。命名前缀规则对跨作用域/成员变量仍全量执行 |
| ADR-023 | SST 跨 CONTINUE 语义按「阶段」区分：仅字符数据（rgb）跨段时 CONTINUE 首字节为 fHighByte 标志；cch/cRun/cbExtRst 头部字段与 rgRun/ExtRst 跳越跨段为裸续接（`StrSource::b_chars` 相位控制）；同时字符计数由「循环迭代数」更正为「UTF-16 码元数」（`rgb = cch×2`，代理对占 2 码元） | 原实现 `src_advance` 无条件消费 flags 字节，run/ext 数据跨段时多吞 1 字节致 SST 后续全错位（实证复现 `richrun`/`phonetic` 两变体，xlrd 与 LibreOffice `XclImpStream` 双基准一致）；原迭代计数使代理对字符串（emoji）多吞 1 码元。回归用例 `sst_richrun_continue`/`sst_phonetic_continue`/`sst_astral` |
| ADR-024 | MERGEDCELLS 覆盖区改区间存储（`Worksheet::vec_merges`，`MergeRange` 四元组），锚点 span 字段拓宽 `u4_rowspan`/`u4_colspan`（uint16 存不下 65536），`Cell::b_hidden` 移除改区间查询；覆盖/列范围循环一律宽类型（uint32） | 原 uint16 循环在 `r2==65535`/`c2==255`（整列/整行合并，Excel 常规操作）回绕死循环（实证 6KB 文件 CPU 满转 600s+ 不止）；全表合并物化 covered 格约 1.2GB，区间存储与 xlrd 同构；span 65536 截断为 0 系死循环掩盖的连带缺陷。MULRK/MULBLANK 同型循环原靠 `kst_off` 下溢巨值「碰巧」触发 break，一并宽类型化。回归用例 `merge_fullcol`/`merge_fullrow` |
| ADR-025 | 单 BLANK(0x0201) 记录与 MULBLANK 一致物化为 `kBlank` 格（含 XF） | 原预扫描计入 extent 但主循环不存格，与 MULBLANK 行为自相矛盾；统一后下游可取空白格样式。已知差异登记：extent 含空白格比 xlrd（无 formatting_info 时忽略 BLANK）宽，仅影响表尾空行/列计数，单元格值对拍不受影响。回归用例 `blank_cell` |
| ADR-026 | 全局子流首记录必须为 BOF（否则 `kParse`）；`parse_worksheet` 拒绝非 type-0 boundsheet（chart/macro/VB），`xls_csv_dump` 跳过之 | 原垃圾流静默产出 0 sheet 的 Workbook（xlrd 报 `Expected BOF record`）；chart 等子流被当 worksheet 解析有误读风险。xlrd 在 book 级直接忽略非 worksheet 条目（`_all_sheets_map = -1`），1:1 镜像。回归用例 `globals_nobof`/`sheet_type_gate` |
| ADR-027 | 新增 `open_ole_owned(vector&&)` 移动所有权入口（`open_workbook_file` 峰值内存 2×→1×）；`read_file_bytes`/`open_ole_file`/`open_workbook_file` 签名改 `std::filesystem::path`；流拼接按目标字节数早停预留 | 原整文件双份拷贝无必要；窄字符路径在 Windows 打不开非 ASCII 文件名，`ifstream(fs::path)` 原生走宽字符 API（std 已覆盖，无引入第三方必要） |
| ADR-028 | `cross_check_xlrd.py` 接受 `--dump=<exe>` 参数并由 CTest 以 `$<TARGET_FILE:xls_csv_dump>` 注入；`error.hpp` 移除自包含 include；`to_string(ErrorCode)` 收口 `std::unreachable()`；硬化编排链接旗移除 `-pie`（勘误 ADR-021） | 原脚本硬编码 `Build/xls_csv_dump.exe`，BuildAsan/BuildHard 编排下对拍实为测基线二进制（消毒器编排交叉验证空转）；自包含 include 为笔误；穷举 switch 后返回属规范 §四「不可达路径」；llvm-mingw（PE 目标）不支持 ELF 式 `-pie`，链接驱动报 `argument unused` 告警，PE 的等价物 `--dynamicbase,--nxcompat` 已配且保留，`-fPIE` 编译旗不变 |
| ADR-029 | 单元测试维持手写用例调度（`xls_unit <case>`），不引入 Catch2/GTest | `../cpp26.md` §七为「推荐」非强制；手写调度零依赖、CTest 直集成、与既有用例形态一致（用例表 + `--all` 兜底）；若后续用例规模显著增长再评估 |
| ADR-030 | SST 字符段「仅含 flag 字节」的 CONTINUE 不再判流结束（`src_get_u8` 与字符循环改为循环推进至有效数据）；串尾孤立高代理项在 `u4_left < 2` 时补 U+FFFD 且不再读越界码元；`cstUnique` 与实际串数不符改报 `kParse`（回归用例 `sst_flag_only_cont`/`sst_lone_hi_surrogate`/`sst_count_mismatch`，`sst_continue_oob` 期望值由 `"A"` 更正为 `"AB"`） | 原 `src_get_u8` 换段后 `st_pos(1) >= size(1)` 即置 `b_bad`，把合法的 flag-only 段当流结束，长串静默截断（xlrd `unpack_SST_table` 在 `charsavail==0` 时继续换表，实测返回 `"AB"`）；原 `u4_left==1` 仍读第二码元并 `-= 2`，无符号下溢 0xFFFFFFFE 后把下一串头部吞进当前串（实测输出 `"�堀"` 且第二串丢失）；SST 截断原为静默接受部分字符串（xlrd 抛异常），与 ADR-031 同口径改显式报错 |
| ADR-031 | 损坏输入显式报错：`walk_records` 返回 `Result`，记录体越过流尾报 `kParse`（原静默 `break` 返回半截数据）；`parse_globals` 校验首记录 BOF 的 dt=0x0005、`parse_worksheet` 校验 dt=0x0010（回归用例 `truncated_record`/`sheet_bof_dt`） | 实测截断记录原返回成功且丢尾部数据（xlrd 抛 `struct.error`）；boundsheet 指向 globals BOF 时原产出空工作表（xlrd 报 `BOF not workbook/worksheet`）。签名变更连带 `parse_globals`/`parse_worksheet` 两处调用点 |
| ADR-032 | DIFAT 链遍历上界取 `min(difat_count + 2, 扇区数 + 1)`；`ole_read_stream` 的 ministream 按 root 条目声明尺寸裁剪（`u8_root_size > 0` 时生效） | 原上界仅由攻击者可控的 `u4_difat_count` 决定：2048 字节文件构造 DIFAT 扇区全 FREE 且末项自指，实测 4000 万次迭代 3.31s，外推 `0xFFFFFFFF` 约 355s 纯 CPU（修复后同文件 0.025s）；合法 DIFAT 链长度不可能超过扇区数。`u8_root_size` 原只写不读，读越 root 声明范围属越界信任 |
| ADR-033 | BIFF5 8 位字符串按 `Workbook::u2_codepage` 解码：新增 `core::decode_8bit_span`，cp1252 用 32 项 `constexpr` 表覆盖 0x80–0x9F（WHATWG 映射，未定义字节落 C1 控制符不抛错），其余码页回落 Latin-1；CODEPAGE 记录改在全局记录主循环前预扫描，确保先于 BOUNDSHEET/FONT/FORMAT 生效；BIFF8 压缩串仍按 Latin-1（MS-XLS 规定压缩串为 Unicode 0x00–0xFF，不随码页） | 实测 cp1252 文件 0x93/0x94/0x80 原解码为 `U+0093/U+0094/U+0080`（C1 控制符），xlrd 为 `“ ” €`；码表自研成本约 30 行，无需 ICU（回归用例 `biff5_cp1252`） |
| ADR-034 | 测试与对拍增强：`make_ole` 支持 <4096 字节流构造 ministream（原恒写主 FAT，小流必走 ministream 而报 `broken fat chain`，ministream 路径零覆盖）；`xls_unit` 增 `--list`/`--all`（同一名字表驱动，`--all` 兜住漏注册用例）；`cross_check_xlrd.py` 改用 `csv` 解析并识别反斜杠转义（分号/引号/换行/制表符不再误判）、布尔断言核对真值、`formatting_info=True` 并逐表比对 `merged_cells`；`xls_csv_dump` 增 `#merges` 行、字符串按 CSV 双引号规则转义、反斜杠与换行/回车/制表符转义；`check_synth.py` 输出目录改到被测 exe 同级 | 原小流构造不出合法 CFB（实测 55 字节流报 `broken fat chain`）；原布尔断言只查 `true`/`false` 字样不核对真值；原对拍未开 `formatting_info`，合并单元格从未与 xlrd 比对（补测后 3 个矩形与 span 完全一致）；原 `split(";")` 在含分号/引号/换行的字符串上误判；原 `Build/synth` 硬编码使三编排共用输出目录 |
| ADR-035 | API 与规范收口：新增 `open_workbook_owned(vector&&)`（免整文件拷贝）、`cell_text(wb, cell)` 与 `CellText{str_value, b_quoted}`（消除每个调用方重解 LABELSST/特殊结果，`xls_csv_dump` 改为调用）、`worksheet_row_count`/`worksheet_col_count`（`u2_maxcol` 是最大列索引、`vec_rows.size()` 是行数，语义易混）；`error.hpp` 的 `fail`/`to_string` 实现移入 `src/core/error.cpp`（ADR-021 同口径，头文件仅声明）；字节循环变量 `b_ch` 改 `byte_ch`（`b_` 前缀专用于 bool）；`meta_fields` 用例覆盖 WINDOW1/DEFCOLWIDTH/COLINFO 三个原无消费者的字段 | 落实规范 §六「头文件仅放声明」与 §二命名前缀一致性；减少调用方重复实现与字段误用 |
| ADR-036 | 审查修复：BOUNDSHEET/FONT/FORMAT 三处 case 入口长度门槛改为版本相关（BIFF5 最短体 7/15/3，BIFF8 分支内补 8/16/4）；新增回归用例 `boundsheet5_empty_name`/`font5_empty_name`/`format5_empty_name`（详见 `code_review.md`） | 原门槛按 BIFF8 体长一刀切，BIFF5 记录无 flags 字节恒短 1 字节，`cch==0`（合法空名/空格式串）时整条记录被静默丢弃：BOUNDSHEET 丢条目致工作表索引错位、FONT/FORMAT 丢条目。实证：cch=0 三案本库 0 条目，xlrd 2.0.2 各 1 条（对拍文件 `Build/review/bs0.xls` 等）；对照 LABEL 的 BIFF8 分支原有 cch=0 处理，证明门槛本应按版本分设 |
| ADR-037 | 只读快速模式 `OpenMode{eFull,eFastRead}`：`open_workbook_file/buffer/owned` 各加带 `OpenMode` 重载（原三函数不动，默认 `eFull`）；`eFastRead` 跳过 FONT/FORMAT/XF 解码（`vec_fonts`/`vec_formats`/`vec_xfs` 留空，单元格/维度/SST/合并/元数据与 `eFull` 完全一致）；配套通用优化（两模式共享、输出不变）：`walk_records` 的 `vector<RecView>` 整表物化改 `RecCursor` 按字节偏移流式产出、`StrSource` 定位层同步改字节偏移（`read_xl_string` 字符逻辑零改动）、`parse_worksheet` extent 预扫遍与物化遍合并为单遍、`load_workbook` 提取 Workbook 流后即释放 `OleFile::vec_data`（open 峰值内存约降 1× 文件大小）；`xls_csv_dump` 增 `--fast`，`cross_check_xlrd.py` 每文件双模式 dump 要求字节一致后再对拍 xlrd（`check_synth.py` 复用自动覆盖）；新增 `xls_bench` 基准与用例 `fast_open_parity`/`fast_sst_intact`/`fast_truncated` | 实测（`xls_bench`，`Test/files` 样张 30 轮）：文本型文件 0.237→0.109ms、0.200→0.078ms（2.2–2.6×），大网格文件 1.173→1.042ms（1.13×，样式少、瓶颈在单元格物化）；样式解码与记录数组物化属纯开销可安全跳过，SST/单元格路径不动保证两模式语义一致，42 用例 + 双模式字节级对拍兜底 |
| ADR-038 | 写入管线首批落地 `src/writer`（合并单元格读写闭环）：`writer/biff` 提供 `WriteWorkbook/WriteSheet/WriteCell` 与 `write_workbook_bytes/write_workbook_file`，序列化 BIFF8 全局流（BOF/WINDOW1/FONT+XF×16/BOUNDSHEET/EOF）与工作表子流（BOF/DIMENSIONS/ROW/LABEL/NUMBER/MERGEDCELLS/WINDOW2/EOF），MERGEDCELLS 按 1027 条/记录拆分；文本恒写非压缩 UTF-16 内联 LABEL（规避压缩串按码页解码的往返歧义）；`writer/cfb` 打包 OLE2 容器（<4096 字节强制 ministream、FAT/DIFAT 链不动点布局）；`MergeRange` 上移 `core/cell.hpp`（`reader::MergeRange` 保留别名）；新增 `core::encode_utf16`（非法 UTF-8 → U+FFFD，与解码侧对称）、`core::write_file_bytes`、`core::OutBytes`（小端写助手，ADR-013 同口径）与 `ErrorCode::kInvalid/kWrite`；写入校验：倒挂合并区间、列越界（格/合并 >255）、空或 >31 码元表名、内联串 >4107 码元、空工作簿均报 `kInvalid`，同坐标单元格后写覆盖（与读侧 `cell_overwrite` 语义一致）；`xls_write_demo` + `Script/check_write_xlrd.py` 将写出文件交 xlrd（formatting_info）对拍合并/单元格/名称 1:1，新增回归用例 `write_merge_roundtrip`/`write_merge_split`/`write_merge_inverted`/`write_validation`/`write_container_paths`/`write_cell_last_wins`/`write_sheet_offsets`/`write_utf16_content` | 读取侧合并单元格已完备（ADR-024/034），本批补齐写出侧并闭环验证：写→读往返断言（含 eFastRead 模式）、1027 拆分边界（1027/1028 位次值）、ministream/常规 FAT/DIFAT（约 14MB、225 FAT 扇区超 109 头部槽位）三容器路径、Unicode 表名/文本（CJK·emoji·代理对）逐字节往返；xlrd 对写出件 1100 条合并两记录拆分对拍一致；限制登记于第六节遗留缺口 |
| ADR-039 | 审查修复第五轮（code_review.md #11–13）：BIFF8 压缩串（fHighByte=0）解码固定 Latin-1（`decode_latin1_span`/`latin1_push`），`read_xl_string` 去 `u2_codepage` 参数——SST 仅存在于 BIFF8；`Workbook::u2_codepage` 默认 1252 改 0（无 CODEPAGE 记录即 Latin-1，与 xlrd `derive_encoding` 默认 `iso-8859-1` 一致）；FORMULA 串结果格在等待 STRING 期间先置空 `opt_str`（STRING 缺失时 `cell_text` 输出空文本而非 `"0"`，迟到 STRING 覆写语义不变）。回归用例 `biff8_latin1_compressed`（原 `sst_cp1252_compressed` 更名翻正）/`biff5_nocodepage_latin1`/`formula_string_missing` | 第三轮 #5 把 BIFF8 压缩串也改按码页解码系方向性错误：xlrd 2.0.2 `unpack_unicode*` 对 BIFF8 8-bit 分支硬编码 `latin_1`（码页仅作用于 BIFF5 `unpack_string`），[MS-XLS] 压缩串为零扩展 UCS-2 语义，与 ADR-033 表述一致而与 #5 改码矛盾；探针实证同一 BIFF8 文件 sheet 名本库 U+20AC vs xlrd U+0080，违反 ADR-009 1:1 门槛。BIFF5 分支维持 ADR-033 码页语义不变（`biff5_cp1252` 用例不受影响） |
| ADR-040 | 快速保存模式 `SaveMode{eFull,eFastWrite}`：`write_workbook_bytes/file` 各加带 `SaveMode` 重载（原两函数不动，默认 `eFull`）；`eFastWrite` 跳过逐项写入校验（倒挂合并/列越界/表名非法字符·长度·重名/内联串超长），契约：单元格须已按（行,列）非降序排列（违者报 `kInvalid`，不排序不纠偏）、其余合法性由调用方保证，合法输入下输出与 `eFull` **字节一致**；配套通用优化（两模式共享、输出不变，为提速大头）：BIFF 工作表记录直写单缓冲（消除每记录 body 临时向量与逐格 `u16string` 分配，LABEL 编码改 `core::encode_utf16_to` 复用 scratch），globals 解析式定长（448+Σ(12+2·码元)）+ 运行时不变量校验（漂移即 `kInvalid` 而非静默坏文件），工作表先于 globals 序列化、按绝对偏移记 BOUNDSHEET filepos 后回填（消除 globals 双序列化与逐表中间向量），`build_cfb` 改接管流所有权（`vector&&`）+ 总扇区预算一次 `reserve` + store 原地补零（消除流→store 拷贝与倍增扩容）；已序单元格免排序免指针回写（乱序仅 `eFull` 回落 `stable_sort`，保持后写覆盖语义）；`xls_write_demo` 增写 fast 副本并由 `check_write_xlrd.py` 断言双模式字节一致；新增 `xls_bench_save` 基准与用例 `write_fast_parity`/`write_fast_unsorted`/`write_fast_no_validate` | 实测（`xls_bench_save`，6k/60k/180k 格各 50/30/10 轮，git worktree 对照 HEAD 基线）：全路径 2.705→0.418ms、25.402→3.852ms、77.131→12.556ms（**6.1–6.6×**，大头为消除逐记录分配与拷贝，两模式同享），`eFastWrite` 较 `eFull` 再快 1–6%（校验本身 O(N) 常数小）；基线慢的根因是每记录两次堆分配 + 3× 载荷拷贝 + 无 reserve 倍增扩容，非校验开销，与 ADR-037 读侧「模式门控纯开销、共享优化扛大头」同构；字节一致性由 64 单元用例 + 68 ctest（含三编排）与 xlrd 对拍双保险 |
| ADR-041 | 字体读写批：读侧 `FontInfo` 由 名/高/粗细/色 四字段扩为全量（增 `u2_attr` 属性位——bit1 斜体·bit3 删除线·bit4 轮廓·bit5 阴影、`u2_escapement` 上下标、`u1_underline`、`u1_family`、`u1_charset`；体长 ≥14 才解头部，名称解码路径不变），新增 `cell_font(wb, cell)` 经 `Cell::u2_xf`→`XfInfo::u2_font`→`vec_fonts` 解析单元格字体（越级返回 nullptr，`eFastRead` 跳样式恒 nullptr）；写侧 `WriteWorkbook` 增 `vec_fonts`（`WriteFont`：名/高/属性位/色/粗细/上下标/下划线/字族/字符集），`WriteCell` 增 `u2_font` 字体索引，FONT 记录按 BIFF8 全字段序列化、XF 数量 `max(16, N)` 且 `ifnt=min(i, N-1)`、单元格 XF=字体索引（空字体表回落单默认 Arial+XF×16+`ixfe=15`，与 ADR-038 字节兼容）；globals 尺寸公式改 `34+24·XF数+Σ(20+2·码元)+Σ(12+2·码元)`；校验：字体索引越界、字体名 >255 码元、字体数 >4096（封死 XF ifnt u16 回绕面，code_review #18，两模式同生效）报 `kInvalid`（`eFastWrite` 越界索引静默收敛末位、长名 cch 截断，沿用 ADR-040 快速模式契约）；用例 `font_attrs`/`write_font_roundtrip`/`write_font_default`/`write_font_validation`/`write_font_fast_clamp`/`write_font_many`（N=20>16 XF 扩容），`check_write_xlrd.py` 增 xlrd 字体表与单元格字体映射对拍 | FONT 记录布局疑点先行排除：OOo 文档与 xlrd `handle_font`（`unpack('<HHHHHBBB', data[0:13])` + `unpack_unicode(data,14,lenlen=1)`）互证下划线@10、字族@11、字符集@12、13 保留、cch@14、flags@15、名@16，且 grbit 位序为 bit0 粗体冗余·bit1 斜体·bit3 删除线（非直觉的 bit0 斜体·bit1 删除线）；xlrd 对本库写出件实测回读 font_list 三条全字段（宋体 italic+weight 700+family 3+charset 134、Calibri struck_out+underline_type 1）及 `cell_xf_index→xf_list→font_list` 单元格映射逐项一致；旧默认路径字节不变由 `write_font_default`（`u1_charset=1` 系统默认，等价旧 @12=1 字节）与既有 70 用例回归兜底 |
| ADR-042 | 公式读写批：新增 `src/formula` 模块（`decode_rpn`/`encode_rpn`，读写共用内建函数表 190+ 项）。读侧 `Cell::opt_formula` 存 A1 文本：FORMULA rgce（BIFF5-8 统一 22 字节头：rw/col/ixfe/result(8)/grbit(2)/chn(4)/cce(u2)/rgce）逐 token 解码为操作数栈 + 优先感知最小括号渲染（一元负号优先于幂，同 Excel 语义），共享公式（SHAREDFMLA，头 10 字节）与数组公式（ARRAY，头 14 字节）经 tExp/tTbl 基址延迟回填，未识别 token 整体降级仅留缓存值；写侧 `WriteCell::opt_formula` 经词法 + 递归下降（cmp<concat<add<mul<pow<unary<postfix%<primary）编译 RPN，函数恒 tFuncVar（ptg+cargs+ift u2，4 字节），FORMULA 记录 grbit=3（fAlwaysCalc\|fCalcOnLoad，缓存值取 `fp8_value`，Excel 打开重算），rgce ≤8204、串与公式同格、未知函数名/越界引用报 `kInvalid` | 三处布局先以生态互证勘定再落码，避免自洽假阳性（本轮教训：自写自读的 81×3 绿不能暴露布局错位，xlwt 真文件一击即中）：① 函数索引 4–28 区间 OpenOffice 文档表与 Apache POI `functionMetadata.txt` 冲突（POI 该区间整体 +1），以 xlwt `ExcelMagic.all_funcs_by_name` + xlwt 实写文件字节双重仲裁取 OO 表（SUM=4 … ROUND=27、LOOKUP=28，29 起两表一致）；② tFuncVar 无独立 prompt 字节（ptg+cargs(1)+ift(u2)，cargs bit7 即 prompt 位），tAttr 为 type(1B)+2B 变长载荷、基础定长 4 字节（choose 另加 2·(nc+1) 跳表）——xlwt `struct.pack("<BBH")` 与 MS 读法殊途同归；③ tRef/tArea BIFF8 行字段全 16 位值、行/列相对标志在 col 字段 bit15/bit14（POI `PtgRef` 布局），tRefN/tAreaN 列偏移为 14 位有符号（OO 文档「signed 14-bit offset」+ 0x2000 符号扩展）；SHAREDFMLA/ARRAY 头偏移以 xlrd 2.0.2 `sheet.py`（`<HHBBxBH`@8 / `<HHBBBxxxxxH`@12）为准。C++ 侧排障记录：`std::string{1, ch}` 花括号初始化命中 `initializer_list<char>` 构造生成两字符串（`{'\x01','+'}`），操作符匹配恒假——改 `push_back` 构造。验证：`formula_*` 单元用例 7 项（编解码往返幂等、非法输入、合成读、共享/数组回填、写读往返双模式字节一致、写校验）+ xlwt 1.3.0 真文件冒烟（SUM/IF/ROUND/MAX/MIN/COUNT/一元/%/比较/连接逐字符一致）+ xlrd 对拍扩展公式缓存值 |
| ADR-043 | 第十四轮审查修复批（code_review #33–#42）：公式解码补 token 族——tAttrChoose 按 [MS-XLS] 2.5.198.59 布局修正（`ptg(1)+grbit(1)+data(2)+rgxtab(2·cxtab)`，data 即 cxtab；ADR-042 旁注「2·(nc+1)」模型有误由本批订正）、ptgSpace(0x18) 跳 2 字节、ptgArray 经 `decode_rpn` 新增第五参 `sp_array`（FORMULA/SHRFMLA/ARRAY 三调用点传 rgce 后续尾段，常量按 `cols-1(1)+rows-1(2)+元素[grbit(1)+载荷]` 五型渲染，数值非有限整条降级）、ptgRange 右操作数原子免括号（区链 `A1:B2:C3` 文本稳定）；编码侧补空参数（tMissArg 往返）与冒号区链（首对 ptgArea + 后续 ptgRange 二元链），交集运算符维持编码子集；`decrypt_workbook_stream` 成功后将 FILEPASS 记录中和（id 两字节与体清零、保留 len 字段维持记录游走对齐，`find_file_pass` 不再命中、二次调用幂等）；`write_file_bytes` rename 失败仅清理临时文件返回 `kWrite`（删除原文件重试的回退路径整块移除，防外部锁场景数据损毁），临时名改 `目标.<rand_hex>.tmp` 唯一后缀（并发保存互不干扰）；写出侧 eFull 增合并区间重叠/重复校验（排序 + 行窗扫描）与合并数 4096 上限（两模式，兼护校验面不被海量区间 O(n²) 放大）；crypt/botan 注释清除（cpp26.md 硬规则）。用例 8 项：`formula_attr_choose`/`formula_ptg_space`/`formula_array_const`/`formula_roundtrip_gaps`/`formula_nonfinite`/`crypt_idempotent`/`write_merge_overlap` + `fs_atomic_write` 强化为目录级 `.tmp` 残留扫描 | #37 触发面为 Excel 保存 `=CHOOSE(...)` 的常规文件（原实现把 rgxtab[0] 当条目数致跳表错位、整条公式文本丢失）；#38 同类（用户键入空格即 ptgSpace，`=SUM( A1 )` 极常见）；#39 数组常量在 FORMULA 记录中位于 rgce 之后、缓存值之前（POI `ArrayPtg`/`ConstantValueParser` 布局取证：元素 grbit 0=空 1=数值 2=字符串 4=布尔 16=错误，定长元素 9 字节含未用填充），单 span 接口拿不到故扩签名（默认参 `{}` 不破坏既有调用）；#35 首版整记录清零（4+54=58 字节）破坏记录游走对齐被 `crypt_roundtrip` 回归当场拦下（BIFF 记录无需 4 字节对齐，58%4=2 使后续 WINDOW1 头错位），改保 len 字段后探针复验记录游走完整；#33/#34 系 #31 修复回退路径自身缺陷（remove-重试在源 tmp 被杀毒/索引进程持锁时先删原文件，Win32 MoveFileExW 序列实证；本平台 rename 原生替换已存在目标，回退块整体无必要） |
| ADR-044 | 第十五轮审查修复（code_review #43）：tAttrChoose 跳表项数订正为 **cOffset+1**（rgce 内 token 总长 `4+2·(cOffset+1)`，`st_pos += (cOffset+1)·2`）——[MS-XLS] PtgAttrChoose 明文「cOffset specifies a value which is **1 less than** the number of elements in rgOffset」与 Rgce 文法 choose-expression（first offset = token 尺寸−4、第 n 分支对应第 (n+1) 偏移）双源定谳；LibreOffice `excform.cxx` AttrChoose 分支 `++nData; aIn.Ignore(nData·2)` 与 xlwt `ExcelFormulaParser` `struct.pack("<%dH" % (nc+1), *jump_pos)`（jump_pos 首项 `2·nc+2` 恰为 token 尺寸−4）交叉实证。ADR-042 旁注「2·(nc+1)」模型本即正确，ADR-043 的「订正」系误判（引据 xlrd `pos += 2·itab` 为其 dump 调试工具同型缺陷——xlrd 2.0.2 formula.py 已剥离 ptg 反编译，非权威），本批恢复。回归用例 `formula_attr_choose` 向量同步纠偏：cOffset=2 补足 3 项 rgOffset（原向量按错误布局构造、对旧码自洽假阳性；纠偏后新码通过、旧码错位解析必拒，双向锁死） | 触发面为 Excel 保存 `=CHOOSE(...)` 的常规文件：第十四轮 #37 修复只改了 data 字段语义（rgxtab[0] 不再当条目数）但跳过量仍少 2 字节，rgce 错位致整条公式文本丢失（同 #20 带）；夹具按 xlwt 真实布局为蓝本重构 |
| ADR-045 | 第十七轮审查修复批（#44/#52 补落 + #55–#60 新修）：① BIFF5 引用 token 布局（第十五轮 #44 报告未落码，本轮实证补上）：tRef 3 字节/tArea 6 字节（行字 0x8000 rowRel/0x4000 colRel + 行 14 位掩码 0x3FFF、列整字节）、tRefN/tAreaN 同宽但相对分量为 14 位带符号行增量（bit13 符号）/8 位带符号列增量——LibreOffice `excform.cxx` ExcRelToScRel 与 xlrd `adjust_cell_addr_biff_le7` 双源定谳；② 共享公式成员平移：`map_shared` 由存模板文本改为存 `SharedDef{模板文本, rgce 副本, 尾段副本, b_shift}`，resolve 期 SHRFMLA 成员经新增 `decode_rpn_member(rgce, 成员行, 成员列, 基行, 基列, …)` 按 `(成员−基)` 平移量逐格重解码（相对分量 `wrap(stored+Δ, 行 65536/列 256)`，N-型 token 基址即渲染格自平移），失败回退模板文本；ARRAY 成员 `b_shift=false` 共享同一文本不平移（数组公式整域显示同一公式）；③ BIFF5 ptgStr 改 `ansi_push`+码页（`decode_rpn` 尾增 `u2_codepage=0` 默认参，既有调用不破坏）；④ FORMULA/SHRFMLA/ARRAY rgce 跨 CONTINUE 拼接（`fn_splice_rgce` 复用 StrSource 裸字节相位，成功才推 `cur.st_pos`，尾段=末 CONTINUE 余量，rgcb 自身再跨 CONTINUE 仍降级——罕见面留观）；⑤ crypt.cpp 三目函数指针改 if/else 直调（第十五轮 #52 报告未落码，`git log -S` 实证）；⑥ 写侧表名禁则补 U+0000/U+0003 含入与首尾 `'`（[MS-XLS] BoundSheet8 stName MUST）、ROW 体字节 13 reserved3 置 1（MUST be 1, and MUST be ignored，布局经 [MS-XLS] 2.4.164 原文亲核：12 位域/13 reserved3/14-15 ixfe_val+G-J）、lbPlyPos 写前 4GiB 门（封 u32 回绕面，同 ADR-041 惯例）；⑦ 第十五轮 #50 mini FAT FREESECT 引据经现行版+2015 存档版 [MS-CFB] 原文复核系规格引文错误（Mini FAT 次扇区表仅 ENDOFCHAIN 语义，无 FREESECT 未用项要求），销案。用例 6 项：`shrfmla_member_shift`（B1*2→B5*2 五行逐格平移，旧码恒模板文本必拒）/`biff5_ref_tokens`（tRef abs/rel+tRefN 增量+tArea 四态，旧码按 BIFF8 宽度错位必拒）/`biff5_ptgstr_codepage`（cp1252 0x80→€）/`formula_continue_rgce`（cce 溢出 CONTINUE 拼接恢复）/`sheet_name_bad_chars`/`row_reserved3_flag`；既有 `formula_read_shared` 锁定的错误预期（跟随格断言 A1+1）按 Excel 语义翻正为 A2+1 | 触发面：②为下拉填充共享公式的全体成员格（ubiquitous）文本坐标错、①为 BIFF5 全部含引用公式文本丢失、③为 cp1252 BIFF5 公式串字面量乱码、④为 22+cce+rgcb>8224 的长公式文本丢失（cce u16 规格可达）——四者皆「缓存值保留、文本降级」级；⑤为规范禁令补落；⑥⑦为规格符合性收口。共享公式平移语义双源：xlrd `rownamerel/colnamerel` 以 `(基+Δ)` 渲染、LibreOffice `SetRelRow(存储−基)` 存相对量按格解析，模型同构 |
| ADR-046 | 统一只读门面 `src/ro`（`cppxls::ro`，参考 python-calamine 设计）：`Reader::open_file/buffer/owned` 单入口自动嗅探（`looks_like_xlsx`→xlsx 管线 / OLE 魔数→xls 管线，嗅探失败新错误码 `kBadFormat`；密码透传——解密为引擎既有能力，超出 calamine）；快慢分层（`sheet_names`/`sheets_metadata` 不触碰 cell，取表才惰性解析并缓存，`sheet_by_name` 未命中报新错误码 `kSheetNotFound`）；`read(idx, ReadOpts)` 产出 `SheetGrid`——类型化 `CellValue`（monostate/bool/int64/double/string/DateVal/TimeVal/DateTimeVal/DurationVal/CellErr；整值 double（≤2^53）拆 int64）稠密网格锚定 used-range（从实际非 kBlank 单元格推导，不信文件 dimension；`b_skip_empty_area=false` 锚回 A1、`opt_nrows` 绝对行号封顶）；样式驱动日期识别（XF→ifmt/numFmtId 统一链：自定义格式表优先（`[h]`/`[mm]`/`[ss]` 括号段判时长、剥引文转义后扫 d/y/m/h/s 判日期）→内置 id 表 14-22/27-36/45-47/50-58；1900 系 serial 60 假闰日与年份界 [1,9999] 外降级回 double（对齐 python-calamine）；v<1→Time、整日→Date、混合→DateTime、时长格式→Duration 负值保号）；`b_formulas` 选装公式文本网格（保留引擎超能力，默认零开销）；`iter_rows(idx)` xlsx 行级惰性迭代（新 `seq_attach(shared_ptr<ZipFile>)` 零拷贝复用打开期 zip、按表名直跳目标表不顺序解压前置表、行宽=该行末格列+1、首行前空行产出 size-0 span、`row_index()` 绝对行号；xls 调用报 `kInvalid`）。**引擎行为变更**：xls `eFastRead` 由跳 FONT+FORMAT+XF 收窄为仅跳 FONT、xlsx `eFastRead` 由整跳 styles.xml 改为仅解析 numFmts+cellXfs（日期判定所需的 ifmt 链保留，FONT 仍跳过——记录计数与体积大头）；seq init 预载最小 numfmt + 捕获 date1904。**顺带修复**：#62 xlsx 错误串→BIFF 码映射错位（`#NAME?`/#NUM!/#N/A 三码错 + 漏 `#GETTING_DATA`，reader/seq 两处同病，与 MS-XLS/openpyxl/自持 rpn.cpp 表勘正）、#63 numFmt `formatCode` 属性从未被读取（恒空串）、#64 `fn_ecb_enc` 死代码告警。用例 14 项（`karr_cases` 142→156）+ `xls_bench_ro` 基准 | used-range 门 `rows×cols > 2^24` 报 `kOutOfMemory`（远端单格面：xlsx 满幅理论 655GB 在 allocate 前拒绝，与引擎 `vec_rows` 连续化同类取舍——README 内存边界节登记）；`CellValue` 的 Date/Time/DateTime/Duration 四结构体 defaulted `operator==`（variant 比较的必要面）；RowIter 行宽语义与 calamine 全宽补齐不同（流式无法预知末列，各行可变宽——消费方按 span.size() 处理，文档明示）；数值 NaN/Inf 保持 double 原样透传（引擎读侧无规范化契约） |

## 八、文档维护约定

- 目录结构、模块边界、第三方依赖、工具链、测试标准发生变化时，须同步更新本文档对应章节与第七节 ADR
- 规范细则的增改一律落在 `../cpp26.md`，本文档只维护项目自身的架构事实与决策

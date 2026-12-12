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
- 编译生成目录为 `Build/`（基线编排）、`build-asan/`（ASan+UBSan 编排）与 `build-hard/`（硬化编排），测试目录为 `Test/`，脚本及工具目录为 `Script/`

### 总体目录布局

```text
LibcppXls/
├── AGENTS.md              # 代理入口：指向 docs/agents/ 下的三份约定
├── ARCHITECTURE.md        # 本架构文档
├── CMakeLists.txt         # 构建脚本（根）
├── README.md              # 项目说明：API 形态、各管线的行为与校验门、基准与质量基线
├── GLOSSARY.md            # 术语表（含回避词）
├── code_review.md         # 结构化代码审查记录
├── code_review_plan.md    # 代码审查提示词（角色设定与流程）
├── docs/                  # 域文档与代理约定：adr/ 是架构决策记录（一决策一文件），agents/ 是议题跟踪、分诊标签、域文档三份约定
├── src/                   # 全部源码，按模块拆分子目录；首方代码一目录一个命名模块：接口单元 <目录>.cppm 放导出声明与供同模块实现单元共用的内部声明（后者在 export 块之外，接口单元不放函数定义；唯一的例外是导出的函数模板 `cppxls::xlsx::readonly_consume`，见 ADR-0009），实现单元为 .cpp、按职责划分，没有首方头文件
│   ├── core/              # 模块 `cppxls.core`，接口单元 core.cppm：公共基础——错误类型、单元格/坐标模型、读侧共享数据模型（Workbook / Worksheet / Cell 与格式附件句柄）、字符串与编码转换、加密、Botan C ABI 垫层
│   ├── ole/               # 模块 `cppxls.ole`，接口单元 ole.cppm：OLE2/CFB 复合文档容器读写（xls 与 xlsx 两个引擎共用，xlsx 的加密包也是 OLE 容器）
│   ├── xls/               # 模块 `cppxls.xls`，接口单元 xls.cppm：.xls 读取与写出（BIFF5/8）
│   ├── xlsx/              # 模块 `cppxls.xlsx`，接口单元 xlsx.cppm：.xlsx 读取与写出（读：完整管线、顺序流式与只读模式三套，共用同一份内部层；写：值四型一期）；实现单元：`reader_common.cpp`（三条读路径共用的内部层——部件读取、工作簿清点 `fn_book_parts`、内容类型与关系遍历、共享串、OOXML 错误码表）、`reader_workbook.cpp`（工作簿部件与打开入口）、`reader_sheet.cpp`（工作表与共享公式回填）、`seq.cpp`（顺序流式与三条读路径共用的内部打开函数）、`readonly.cpp`（只读模式：打开入口、每表解析与回退完整管线，格子读取直接驱动顺序流式的游标，见 ADR-0009）、`writer.cpp`（写出）、`zip.cpp`（容器）
│   ├── formula/           # 模块 `cppxls.formula`，接口单元 formula.cppm：公式：RPN↔A1 文本编解码（读写共用）
│   └── third_party/       # 第三方开源库（Botan / zlib 两份 vendored 副本）
├── Build/                 # 编译生成目录，基线编排（CMake 构建输出，不入库）
├── build-asan/            # 编译生成目录，ASan+UBSan 编排（不入库）
├── build-hard/            # 编译生成目录，硬化编排（不入库）
├── Test/                  # 测试目录（单元测试与基准；夹具头 `args.hpp`、`xml_fixtures.hpp` 保留头文件形态；手工夹具与基准语料生成器是两个测试模块 `cppxls.test.fixture`、`cppxls.test.corpus`，各由接口单元 `fixture.cppm`、`corpus.cppm` 与同名实现单元 `.cpp` 组成，由静态库 `cppxls_test_support` 承载，实现不放头文件；单元测试 `xls_unit` 按被测模块分翻译单元：`unit.cpp` 是用例注册表与运行器，`case_<模块>.cpp` 每个文件放一簇用例及其私有助手，全部用例的原型在 `unit_cases.hpp`，跨文件共用的助手在 `unit_common.hpp` 与 `unit_common.cpp`（`inline namespace detail`）；两个头只放声明，`case_<模块>.cpp` 由 `CMakeLists.txt` 以 `file(GLOB ... CONFIGURE_DEPENDS)` 收集，新增用例文件不必改构建脚本；手搭 BIFF 流与 OLE 容器用的记录号、BOF 字段与扇区布局常量集中定义在夹具模块的接口单元里，`kU2Rec*` 一类记录号取自 `core::Record`）
└── Script/                # 脚本及工具目录（Python 交叉对拍；共享模块 `dump_util.py` 放调用被测程序的样板、转储的 CSV 解析与表头、合并区解析，七个脚本共用，顶层不引入第三方库；`gen_unit_cases.py` 在 CMake 配置阶段从用例注册表取用例名、生成 CTest 逐例清单并校验注册表，`check_unit_cases.py` 是对应的 ctest 条目 `unit_registry`）
```

> 上述 `src/` 模块拆分为初始建议，随开发推进可在本文档同步修订；「`src/` 下按模块建子目录、第三方库进 `src/third_party/`、编译输出进 `Build/`、测试进 `Test/`、脚本工具进 `Script/`」为硬性约定。

模块间的依赖方向见 `docs/adr/0006-named-modules.md`：`core` 不依赖其他模块，`ole` 与 `formula` 只依赖 `core`，`xls` 与 `xlsx` 各自依赖 `core`、`ole`、`formula`，两个引擎互不依赖。

## 四、编码规范

以 [`../cpp26.md`](../cpp26.md) 为唯一规范源，涵盖命名、格式、自由函数编码、RAII / 智能指针资源管理、强制转换 `_cast` 风格、错误处理（`std::expected` 等）、依赖选型（std → Boost → 自研）、标准库回退策略、注释禁令等全部细则。

本项目无附加、无豁免。标准库回退策略产生的每项回退决策记录于 `docs/adr/`。导出的函数模板只能在接口单元里定义，是 `cpp26.md` 第六节与第三节「接口单元不放函数定义」的一处必要例外，记在 ADR-0009（目前只有 `readonly_consume` 一处）。

### 命名前缀扩展

`cpp26.md` 的「命名」条款只列出常用类型前缀并注明「可按项目扩展」。本小节是本项目依该条款做的扩展，属于规范授权的项目细化，不构成对规范的附加或豁免，与第七节「本文档只维护项目自身的架构事实与决策」相容。它是存量改名与代码评审的依据，适用于 `src` 与 `Test` 下的 C++ 代码：分模块改名的票是 issue #39–#43，枚举值的切换是 issue #44。`Script/` 下的 Python 脚本不适用类型前缀，脚本侧的约定见 issue #28（文件读写显式指定 UTF-8、显式检查代替 `assert`、缺命令行参数时打印用法并返回 2、路径由 CTest 注入、第三方库缺失时按退出码 77 跳过）。

**类型前缀表**

变量名格式是「类型前缀_助记符」，与 `cpp26.md` 一致。表是完整的，规范已列出的几项也照录进来以便查表；与规范重复的几项以规范为准。

| 类型 | 前缀 | 说明 |
|------|------|------|
| 无符号整型 | `u1_`、`u2_`、`u4_`、`u8_` | 按字节宽度；规范示例写作 `uint4`，本项目沿用存量写法 |
| 有符号整型 | `i1_`、`i2_`、`i4_`、`i8_` | 按字节宽度，`int` 是 32 位，用 `i4_`；规范示例写作 `int4` |
| `std::size_t` | `st_` | |
| 浮点 | `fp4_`、`fp8_` | `float` 与 `double` |
| `bool` | `b_` | |
| 枚举 | `e_` | 不为各个枚举类型另设缩写 |
| 字符与码元 | `ch_` | `char`、`char8_t`、`char16_t`、`char32_t`、`wchar_t` 不分宽度 |
| `std::byte` | `byte_` | |
| `std::string`、`std::string_view` | `str_` | |
| `std::u16string`、`std::u16string_view` | `str16_` | UTF-16 串 |
| `std::optional` | `opt_` | |
| `std::span` | `sp_` | 不再用于 `string_view` |
| `std::unique_ptr` | `up_` | 含 `using` 出来的句柄别名 |
| 裸指针 | `p_` | 非拥有 |
| 迭代器 | `it_` | |
| lambda 与内部函数 | `fn_` | 模块内跨实现单元共享的内部函数同此 |
| 顺序容器 | `vec_` | `std::vector`、`std::inplace_vector` 等 |
| 关联容器 | `map_`、`set_` | map 系与 unordered map 系用 `map_`，set 系与 unordered set 系用 `set_` |
| 自定义类型 | 「类型缩写_助记符」 | 缩写见下面的自定义类型表 |

**写法约定**

- `const` 局部变量按类型前缀命名，不加 `k`；函数内的 `constexpr` 局部同样处理。
- 文件作用域与命名空间作用域的具名常量用 `kCamelCase`，形态如 `kStSector`、`kU4RowMax`。枚举值同样是 `kCamelCase`（`OpenMode::kFull`、`SaveMode::kFastWrite`），原先带 `e` 前缀的 27 个枚举值已在 issue #44 一次切换。
- 成员变量同样带类型前缀（`Workbook::u2_active_sheet`），与局部变量、参数一致。
- 库内不调用 `memcpy`、`memset` 这类 libc 缓冲函数：`-Wunsafe-buffer-usage` 连带的 libc 调用检查会告警，而库侧零抑制是基线。拷贝与清零用 `std::ranges::copy`、`std::ranges::fill`，按位重解释用 `std::bit_cast`；告警抑制全仓只有 `Test/args.hpp` 读 `argv` 一处，基线与其余写法约定见 README 质量基线与第六节。

**自定义类型的缩写**

缩写全库唯一：两个类型不用同一个缩写，也不与上表的前缀相同。存量代码里已经普遍在用的缩写照先例，其余取类型名里有区分度的一段（两到四个字符，或一个完整的词）。枚举类型不设缩写（变量用 `e_`）；三个删除器 `HashCtxFree`、`AesCtxFree`、`Rc4CtxFree` 没有变量，四个 `unique_ptr` 别名 `HashHandle`、`AesHandle`、`Rc4Handle`、`FormatAttachment` 的变量用 `up_`，这七个类型不设缩写。`WriteCell`、`WriteSheet`、`WriteWorkbook`、`SharedPend` 在 xls 与 xlsx 两个命名空间各有一份，缩写相同。

| 类型 | 缩写 | 类型 | 缩写 |
|------|------|------|------|
| **`core`** | | | |
| `AesCtx` | `aes` | `AgilePlan` | `aplan` |
| `Cell` | `cell` | `CellText` | `ctext` |
| `CipherRun` | `crun` | `ColInfoRec` | `col` |
| `CryptInfo` | `crypt` | `Error` | `err` |
| `FontInfo` | `font` | `FormatInfo` | `format` |
| `HashCtx` | `hash` | `HashDigest` | `dig` |
| `HashSpec` | `hspec` | `MergeRange` | `range` |
| `OutBytes` | `ob` | `Rc4Ctx` | `rc4` |
| `Rc4Key` | `key` | `Result` | `res` |
| `RowData` | `row` | `SheetInfo` | `sinfo` |
| `StdPlan` | `splan` | `Workbook` | `wb` |
| `Worksheet` | `ws` | `XfInfo` | `xf` |
| `XmlCursor` | `cur` | `XmlPick3` | `pick` |
| **`formula`** | | | |
| `Ast` | `ast` | `DepthScope` | `scope` |
| `Frame` | `frame` | `FuncDef` | `def` |
| `Node` | `node` | `Parser` | `ps` |
| `RefField` | `ref` | `RpnReader` | `rd` |
| `RpnText` | `rtext` | `Tok` | `tok` |
| **`ole`** | | | |
| `CfbLayout` | `layout` | `OleEntry` | `oentry` |
| `OleFile` | `ole` | | |
| **`xls`** | | | |
| `GlobalsState` | `gl` | `PendCell` | `pcell` |
| `RecCursor` | `rcur` | `RecView` | `view` |
| `RgceSegment` | `seg` | `SharedDef` | `sdef` |
| `SharedPend` | `pend` | `SheetDims` | `dims` |
| `SheetState` | `sh` | `StrSource` | `src` |
| `WriteCell` | `wcell` | `WriteFont` | `wfont` |
| `WriteSheet` | `sheet` | `WriteWorkbook` | `wwb` |
| **`xlsx`** | | | |
| `A1Ref` | `a1` | `BookParts` | `bparts` |
| `CellParts` | `parts` | `ReadOnlyBook` | `rbook` |
| `ReadOnlyCursor` | `rocur` | `SeqCell` | `scell` |
| `SharedMaster` | `master` | `SheetCells` | `cells` |
| `SheetWalk` | `walk` | `XlsxState` | `state` |
| `SeqStream` | `stream` | `ZipEntry` | `entry` |
| `ZipFile` | `zf` | `ZipItem` | `item` |
| `ZipMeta` | `meta` | | |
| **第三方** | | | |
| `z_stream`（zlib） | `stm` | `CPINFO`（Win32） | `cpinfo` |

Botan 的类型只作为 `std::unique_ptr` 的模板实参出现，没有变量，不列。

仅测试用的类型（只在 `Test` 下出现）：

| 类型 | 缩写 | 类型 | 缩写 |
|------|------|------|------|
| `ByteBuilder` | `bb` | `CaseEntry` | `centry` |
| `ChainForm` | `chain` | `CopyPool` | `pool` |
| `CorpusCell` | `ccell` | `CorpusParams` | `params` |
| `DimsCell` | `dcell` | `FuzzInput` | `input` |
| `NestingProbe` | `probe` | `OleSpec` | `ospec` |
| `PctPartRow` | `pctrow` | `ReadSemColRow` | `semcol` |
| `ReadSemRstRow` | `semrow` | `RoCase` | `rcase` |
| `RoOut` | `out` | `RoWant` | `want` |
| `ScanLookup` | `lookup` | `ScanNameCp` | `namecp` |
| `ScanOutcome` | `outcome` | | |
| `ScanRow` | `srow` | `ScanTrace` | `trace` |
| `WantCol` | `wantcol` | `XlEntry` | `xlentry` |
| `XlSeg` | `xlseg` | `XlsTimes` | `xls` |
| `XlsxOpenCase` | `ocase` | `XlsxOpenSample` | `sample` |
| `XlsxOpenSamples` | `samples` | `XlsxSpec` | `spec` |
| `XlsxTimes` | `xlsx` | `ZipSpec` | `zspec` |

**表外类型的最小补齐**

`cpp26.md` 的常用前缀没有覆盖、项目代码里用到的标准库与第三方类型，按存量多数用法补齐：

| 类型 | 前缀 | 说明 |
|------|------|------|
| `std::array` | `arr_` | |
| `std::error_code` | `ec_` | |
| `std::filesystem::path` | `pth_` | |
| `std::filesystem::directory_entry` | `dentry_` | |
| `std::expected` | `res_` | 与自定义类型 `Result`、`std::from_chars_result` 同前缀 |
| `std::from_chars_result`、`std::to_chars_result` | `res_` | 与自定义类型 `Result` 同前缀，是存量的统一写法 |
| `std::function` | `fn_` | 与 lambda 同前缀 |
| `std::initializer_list` | `vec_` | |
| `std::ifstream`、`std::ofstream` | `fs_` | |
| `std::pair` | `pair_` | |
| `std::random_device` | `rnd_` | |
| `std::streamoff` | `st_` | |
| zlib 的 `uLong`、`uLongf` | `u8_` | 按存量多数用法（3 处里 2 处）；`unsigned long` 在 Windows 上是 4 字节，这个前缀不表示宽度 |

`std::shared_ptr` 首方代码里不用（ADR-0004：库内清零；`src/third_party` 下 Botan 副本里的几处不在此列），不设前缀。

**与存量写法的差异**

存量里有过、已在 issue #39–#43 改完的几类写法（五个模块与 `Test` 下的 C++ 代码；Python 脚本不在此列），列在这里供评审新代码时对照：

- `const` 局部带 `k`：去掉 `k`。
- `int` 写成 `i_` 或 `int4_` 的改 `i4_`；`double` 写成 `fp_` 的改 `fp8_`；`std::optional` 写成 `o_` 的改 `opt_`。
- 具名常量的下划线写法与类型段小写的写法，改 `kCamelCase`。
- 只有缩写、没有助记符的名字，按「类型前缀_助记符」补全。
- 一个名字指几个类型的，按上面的表拆开。

除枚举值的切换（issue #44）之外，`src` 与 `Test` 下的 C++ 代码已按本小节改完；没有规则的只有模板形参类型的变量。

## 五、构建工具链

- **编译链（定版）**：llvm-mingw **Clang 23**（UCRT 运行时），链接器 ld.lld；构建系统 **CMake**
- 满足 `../cpp26.md` 对编译器「Clang 21+」的最低要求；本机 `gcc.exe` 为 llvm-mingw 的 clang 壳，无真 GCC 可用，GCC 路线仅留 CI 待办
- 标准库以 `import std;` 引入，依赖 std.cppm 预编译 PCM（硬化编排下 std.pcm 须同享 `-fstack-protector-strong`）
- 自有代码为五个命名模块（`cppxls.core`、`cppxls.ole`、`cppxls.formula`、`cppxls.xls`、`cppxls.xlsx`），模块 BMI 各构建树独立生成、随三编排旗级（硬化编排下 BMI 带 `-fstack-protector-strong`，旗级失配即被 clang 拒载）；std PCM 挂为全部 C++ 翻译单元的依赖，五个库接口单元与两个测试模块的接口单元不在目标的源文件属性里，须显式点名；CMake 最低版本 3.28
- 编译/链接旗级（含 `-O2`、函数级裁剪、消毒器与硬化编排）以 `../cpp26.md` 为准，本文档不重复

## 六、测试标准

- **0 告警 0 错误**：全工程在全部旗级编排（基线 / 消毒器 / 硬化）下编译零 warning、零 error；任何测试失败即不通过。公共告警旗标在 `cpp26.md` 的 `-Wall -Wextra -Wpedantic` 之外另加 `-Wunsafe-buffer-usage`（经编译器支持探测后加入；自有代码零诊断，库侧零抑制；第三方目标以 `-w` 静默编译、`botan_all.h` 以系统包含路径隔离；写法约定见 README 质量基线）
- 三编排构建：`cmake -B Build`（基线）、`cmake -B build-asan -DCPPXLS_ASAN=ON`、`cmake -B build-hard -DCPPXLS_HARDENED=ON`；各自 `ctest` 全集通过
- CTest 逐例清单：`xls_unit` 的每个用例是一条 ctest 条目。清单不在 `CMakeLists.txt` 里手写，由 `Script/gen_unit_cases.py` 在配置阶段从 `Test/unit.cpp` 的注册表（函数封装器表）读出；脚本同时核对注册表、`Test/unit_cases.hpp` 的原型与 `Test/case_*.cpp` 里的用例定义，三者在任何一处多出、缺少或名字对不上（重名、行内用例名与函数名不符、定义未登记、登记无定义、原型无定义、定义无原型、表内无法识别的行）即配置失败。注册表、原型头、生成脚本与各用例文件列为 `CMAKE_CONFIGURE_DEPENDS`，改动后直接构建会自动重新配置。逐例条目与 `unit_registry`、七条交叉对拍一样依赖 Python；未找到 Python 时它们一并跳过并打配置告警，`unit_all` 与 `fuzz_xml_truncate` 仍然登记
- **三方库交叉验证**：与 Python 生态（openpyxl / pandas 等）及其他三方 Excel 读写库对同一批用例文件做读写交叉比对
- **1:1 完全通过**：读取结果（单元格值、类型、合并单元格区间、公式等）与三方库逐项一致；写出的文件经三方库回读，内容 1:1 一致；任何一项不符即判不通过
- 上述为合并/发布硬性门槛

### 遗留缺口

- BIFF5 码页：Windows 上已销案（ADR-0007）——cp1252 按内置 WHATWG windows-1252 码表解码 0x80–0x9F（确定性强、不依赖系统），其余码页（cp936 / cp1251 / cp1250 等）经 `MultiByteToWideChar` 按系统码页转换，解出的 UTF-16 接入既有的 UTF-16→UTF-8 路径，非法字节出一个 U+FFFD 且不吞掉后续字节；无 CODEPAGE 记录时默认 0 即 Latin-1（与 xlrd 默认 `iso-8859-1` 一致）。遗留：码页转换仅限 Windows，非 Windows 平台其余码页仍回落 Latin-1；Win32 不认的码页、伪码页号 0–3（随系统而定）与不接受 `MB_ERR_INVALID_CHARS` 的码页（UTF-7、ISO-2022 系列等带状态编码）在 Windows 上同样回落 Latin-1
- LABEL 跨 CONTINUE 已拼接；FORMULA/SHRFMLA/ARRAY 的 rgce 跨 CONTINUE 已拼接（尾段取末 CONTINUE 余量），但 rgcb（ptgArray 常量数据）自身再跨 CONTINUE 仍降级（`22+cce+rgcb` 双溢出，现实文件罕见）
- 公式子集边界：读写仅覆盖 A1 引用与单表表达式；跨表引用（tRef3d/tArea3d，需 EXTERNHEET/SUPBOOK 解析）、定义名（tName/tNameX）、自然语言引用（tNLR）解码即整体降级（`opt_formula` 空、缓存值保留）；读侧已覆盖 tAttrChoose 跳表、ptgSpace 空格 token、ptgArray 数组常量（常量数据取自 rgce 后续记录尾段，数值/布尔/错误/空/字符串五型渲染为 `{…}` 文本）、冒号区链与空参数（`IF(A1,,B2)`、`A1:B2:C3` 往返字节稳定）、BIFF5 引用 token 四型（tRef/tArea 3/6 字节实际坐标 + tRefN/tAreaN 增量）、共享公式成员逐格相对平移与数组公式整域共享文本；编码侧子集：交集运算符（空格 isect，解码产出 `A1 B2` 文本再编码报 `kInvalid`）与数组常量字面量 `{` 不支持（失败干净）；写出恒 tFuncVar 变参形态（Excel/LibreOffice/xlrd 均接受）、缓存结果恒数值（字符串结果公式写出后打开重算）、数组/共享公式不回写（回写场景每格独立展开为普通 FORMULA）；xlwt 以 tAttrSum 替代 SUM 函数调用的非规范写法按 attr 语义丢弃（显示为裸区域，值域不变）
- 写入管线首批限制（字体部分已解除）：仅 BIFF8 写出（BIFF5 只读）；字符串走内联 LABEL，UTF-16 码元数 > 4107（单记录体 8224 上界）报 `kInvalid`，SST 跨 CONTINUE 写出未实现；字体之外样式（对齐/边框/填充/数字格式）仍最小表（XF 零值、ifmt=0），ROW 记录恒 `ixfe=15`；合并覆盖区不物化 BLANK 格（MERGEDCELLS 记录本身控制渲染，覆盖区格无独立样式）。快速保存 `kFastWrite` 只跳过逐项语义校验（合并区倒挂与重叠、字体索引越界、表名禁则字符与查重、字符串与公式同置一格；越界字体索引静默收敛到末位），并要求单元格已按（行，列）升序，否则报 `kInvalid`（被跳过的同坐标覆盖与合并区间语义仍由读取端兜底）。结构性校验门在两种模式下同样生效——表数与字体数上限、表名与字体名长度、行列上限（65535 × 255）、非法 UTF-8、内联串长度、公式编译（长度/嵌套/字面量上限）、合并区数上限、工作簿流偏移上限——越界即报 `kInvalid`，不落盘；完整清单见 README 写出管线一节
- OLE 已知差异登记：小于 4096 字节却存于主 FAT 链的流（writer 违反 [MS-CFB]），本库按规范走 ministream 路径并报 `kParse`（minifat 无链即 `broken fat chain`）；xlrd 对此类违规文件宽容回退主链。规范正确性与 xlrd 兼容性二选一，取前者，不追改
- 与 xlrd 的已知差异（行列计数）：最大 ROW 行号大于最大单元格与合并区行号的工作表——例如只有 ROW 记录、没有任何单元格记录——本库 `worksheet_row_count()` 取该 ROW 行号加 1、`worksheet_col_count()` 取 1、`Worksheet::b_empty` 为 false，xlrd 2.0.2 为 0×0（`sheet.py` 的 ROW 分支只在 `formatting_info` 下建行属性，不计入 `nrows`/`ncols`）。原因在 `src/xls/reader_sheet.cpp` 的 `parse_worksheet`：ROW 记录分支把行号并入行上界并把 `b_empty` 置 false——第三轮审查修空表幻影行列时把 ROW 记录列为表非空的三个信号之一，用例 `fast_open_parity` 以 `vec_rows.size() == 6` 锁定（其单元格与合并区最大只到第 3 行）。保留不改的理由：口径与 [MS-XLS] 一致——2.2.1 规定含数据或行格式的行各写一条 Row 记录，2.4.90 规定行有默认格式时已用范围的行界包含该行、列界不受影响，除非范围否则为空则列界包含第一列；xlrd 的 `nrows`/`ncols` 是含数据的矩形而非已用范围。影响范围：只影响行列计数（`xls_csv_dump` 会多打出这些空行），单元格值、类型与合并区无差异，`Script/cross_check_xlrd.py` 的逐格对拍不受影响；`Script/check_synth.py` 对这一形态只比单元格值并跳过行列数比较。实验核对（未入库）：去掉 ROW 记录对行界的贡献后 176 个用例只有 `fast_open_parity` 失败，六个夹具的转储不变
- 解码器对长运算链逐个拼串：`src/formula/decode.cpp` 的 `fn_push_binary` 每遇到一个二元运算符就新建一个字符串（左操作数、运算符、右操作数依次拼接成一个新串），一条 n 项的链要做 n−1 次这样的拼接，每次都复制此前累积的全部文本，耗时随 rgce 长度的平方增长。实测（2026-12-11，基线编排，进程绑定在一个性能核上，取 21 轮最小值，三次运行；临时探针直接调用 `cppxls::formula::decode_rpn`，未入库）：全是 `ptgInt` 与 `ptgAdd` 的链，rgce 5471 字节 0.20–0.22 ms、21879 字节 1.42–1.59 ms、43759 字节 6.5–7.0 ms、65355 字节 16.3–18.6 ms，过 2 万字节之后长度加倍、耗时涨到四倍以上。读侧 rgce 的长度由 FORMULA 记录里 16 位的 `cce` 字段限定，至多 65535 字节（跨 CONTINUE 拼接也受它约束），所以单个 FORMULA 记录的上限形态约 18 ms；写侧另有 8204 字节的门，对应形态 0.33 ms。单个记录的代价不大，但不可信文件可以塞很多条，每条约 17 ms、线性累加。修法方向是向同一个字符串缓冲区追加、而不是每个节点各建一个字符串，未做，登记备查
- `Cell` 体 72 字节（`std::optional<std::string>` 40 + `u4_sst` 4 + ...），`opt_str` 与 `u4_sst` 并存属有意取舍：LABEL/RSTRING/公式串复制文本，LABELSST 只存索引共用 SST，避免重复字符串占内存；稀疏行设计已消掉稠密网格内存问题，暂不为缩小结构体引入 variant 复杂度

## 七、文档维护约定

- 目录结构、模块边界、第三方依赖、工具链、测试标准发生变化时，须同步更新本文档对应章节；架构决策记录于 `docs/adr/`（顺序编号，每决策一文件）
- 规范细则的增改一律落在 `../cpp26.md`，本文档只维护项目自身的架构事实与决策

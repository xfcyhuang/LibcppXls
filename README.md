# LibcppXls

基于 **C++26** 的 Excel 工作簿读写库：`.xls`（OLE2/CFB 容器 + BIFF5/8 记录流）与 `.xlsx`（ZIP 容器 + OOXML XML 部件）。

- 依赖极简：标准库以 `import std;` 引入；外部代码仅 Botan 3.14 最小化裁剪（MD5/SHA-1/SHA-256/SHA-512/RC4/AES）、zlib 1.3.2.1 全量、libxml2 2.16.0 裁剪（xmlReader 流式）三份 vendored 副本（`src/third_party`）；UTF-16/Latin-1/cp1252 编码转换自研
- 错误一律以返回值传播（`std::expected`），全库无 `try`/`catch`/`throw`
- 自由函数 + 聚合 `struct` 编码，无类继承体系
- 目录即格式：`src/xls`（xls 读写，命名空间 `cppxls::xls`）、`src/xlsx`（xlsx 读，命名空间 `cppxls::xlsx`）、`src/ro`（统一只读门面，命名空间 `cppxls::ro`）、`src/core`（共享工具与数据模型）、`src/formula`（共享公式编解码）
- 工具链：llvm-mingw Clang 23 + CMake；三编排（基线 / ASan+UBSan / 硬化）零告警

## API 形态

xls 与 xlsx 入口各自独立暴露，共享同一套数据模型（`cppxls::xls::Workbook`/`Worksheet`/`Cell`）：

- `.xls` 读取：`cppxls::xls::open_workbook_file/buffer/owned`（可选 `OpenMode` 快速模式、密码）
- `.xls` 写出：`cppxls::xls::write_workbook_bytes/file`（可选 `SaveMode`、密码）
- `.xlsx` 读取：`cppxls::xlsx::open_xlsx_file/buffer/owned`（同一 `OpenMode` 语义，带密码重载解密 ECMA-376 加密工作簿）；容器嗅探 `looks_like_zip`/`looks_like_xlsx`
- 统一只读入口（推荐消费方式）：`cppxls::ro::Reader::open_file/buffer/owned`（`src/ro`）——格式自动嗅探 xls/xlsx（含加密容器，密码可选透传），单入口双格式
- 工作表解析统一入口：`cppxls::xls::parse_worksheet(wb, idx)`——按 `wb.b_xlsx` 自动分流到 xlsx 管线，`cell_text`/`cell_font`/行列计数等消费端对两种格式通用

## 已完成部分

**xlsx 读取管线（`src/xlsx`）**

- ZIP 容器解包：EOCD 尾部扫描、中央目录遍历、stored/deflate 两种压缩（deflate 走 zlib 裸流 `inflateInit2(-15)`）、解压后 CRC32 校验、单部件 512MB 上限防解压炸弹、ZIP64 明确报不支持、条目名大小写不敏感回落
- OOXML 部件解析：`[Content_Types].xml` Override 表、`xl/workbook.xml`（表名/顺序/可见性/activeTab/date1904）、`xl/_rels/workbook.xml.rels`（相对/绝对/`..`/百分号编码路径归一化）、`sharedStrings.xml`（含富文本 `<r>` runs 拼接、实体解码）、`styles.xml`（fonts/numFmts/cellXfs 映射到 `FontInfo`/`FormatInfo`/`XfInfo`）
- 工作表：A1 坐标解析（行至 1048576、列至 XFD）、`t` 六型（n/s/str/inlineStr/b/e）、OOXML 错误串到 BIFF 错误码映射（未知错误 0xFF）、`<f>` 公式文本（去前导 `=`）、共享公式主从回填（encode_rpn→decode_rpn_member 相对引用重锚定，BIFF 256 列外引用降级为主公式原文）、`<mergeCell>` 锚点 span、`<cols>`/`sheetFormatPr` 列宽（×256 存储惯例）
- 产出结构与 BIFF 管线逐项同构：行升序连续、行内列升序、`b_empty` 0×0 空表、稀疏网格、`cell_text`/`cell_font` 直接可用
- **顺序流式极速读取（`src/xlsx/seq.hpp`，`cppxls::xlsx::seq_open_file/buffer/owned` + `seq_sheet_next` + `seq_cell_next`）**：forward-only 游标，只许顺序消费、无随机访问。跳过网格构建（无有序 map/连续行向量）、样式、共享公式重锚定与 `</sheetData>` 之后全部内容；属性零拷贝（`xml_attr_view` 直取 libxml 内部缓冲）、数值 `<v>` 即时 `from_chars` 解析不落字符串、SST 文本以 `string_view` 直读（视图有效期至下一次 `seq_*` 调用）。20000×8 数值表实测 1.58×（67ms vs 106ms），全/快语义与完整管线一致（141 例单测覆盖）。剩余耗时为 libxml 逐节点步进，再上量级需换自研扫描器（未做，保持零手写解析原则）
- 内存与性能基线：xlsx 打开仅持压缩包单份副本（`Workbook::sp_xlsx_zip` 缓存已解析的中央目录，多表解析零重拷）；网格构建按"deque 收集 + 稳定排序 + 重复坐标末胜去重"单遍完成（无逐格树节点分配）；ECMA-376 KDF 全程复用单一哈希器、包解密复用单一 AES 密钥表并整段批量 ECB；已知边界：`vec_rows` 连续到最大行，xlsx 尺度下远端单格最坏可致 ~32MB 空 RowData（与 BIFF 语义对齐的既定权衡）；xlsx 路径下 `vec_stream` 为空
- XML 解析经 `core/xmllib` 桥接 TU 与 `import std;` 隔离（botan 同模式）；libxml2 错误映射为 `kParse` 并携带行号
- **xlsx 加密读取（ECMA-376，`core/ooxml_crypt`）**：OLE 容器（EncryptionInfo + EncryptedPackage 流）+ 密码解密为 zip 后进原 xlsx 管线。Agile（4.4，Excel 2010+：SHA-1/256/512 KDF + AES-128/192/256 CBC 分段解密，段 IV = H(keySalt + u32le(i))）与 Standard（3.x/4.2，Excel 2007：SHA-1 50000 迭代 + X.2 扩展 + AES-ECB）两代全支持；块密钥、迭代序（H(u32le(i)+h)）与 msoffcrypto-tool 逐字节一致，已知答案向量内置于单测；密码错误报 `kWrongPassword`、未给密码报 `kUnsupportedEncryption`、Extensible（4.3）报不支持
- 边界：xlsx 跨表引用公式按原文保留；Agile 数据完整性 HMAC 校验跳过（可选字段）

**统一只读门面（`src/ro`，`cppxls::ro`，参考 python-calamine 设计）**

- 单入口 `Reader::open_file/buffer/owned(path, [password])`：zip 魔数→xlsx 管线、OLE 魔数→xls 管线（含 OLE 封装加密包嗅探与密码透传），无法识别报 `kBadFormat`——解密能力超出 calamine
- 快慢分层：`sheet_names()`/`sheets_metadata()`（名称/类型/可见性）不触碰单元格数据；`sheet_by_name/index` 后 `read()` 才惰性解析该表并缓存于 Reader 内，未命中表名报 `kSheetNotFound`
- 类型化单元格值 `CellValue`：`variant<monostate, bool, int64, double, string, DateVal, TimeVal, DateTimeVal, DurationVal, CellErr>`——整值数值拆 int64、错误为具名枚举（`err_text` 还原 `#DIV/0!` 等，超出 python 绑定吞错误的语义）、空为 monostate
- **样式驱动的日期识别**：XF→ifmt/numFmtId 统一链（xls FORMAT 表与 xlsx numFmts 同一解析路径），自定义格式 `[h]`/`[mm]`/`[ss]` 括号段判时长、剥引文转义后扫 token 判日期，内置 id 表（14-22/27-36/45-47/50-58）；1900/1904 双纪元、1900 系 serial 60 假闰日与年份越界降级回 double（对齐 python-calamine）；v<1→Time、整日→Date、混合→DateTime、时长格式→Duration（负值保号）
- `read(idx, ReadOpts)` 产出 `SheetGrid`：稠密网格锚定实际单元格推导的 used-range（不信文件 dimension），`b_skip_empty_area=false` 锚回 A1 补空、`opt_nrows` 绝对行封顶、`b_formulas` 选装公式文本网格（去前导 `=`，引擎超能力保留）；合并区间随网格透出；`rows×cols > 2^24` 报 `kOutOfMemory`（远端单格面在分配前拒绝）
- `iter_rows(idx)` 行级惰性迭代（仅 xlsx；xls 报 `kInvalid`）：零拷贝复用打开期 zip（新 `seq_attach`），按表名直跳目标表（不顺序解压前置大表），逐行产出 `span<const CellValue>`（行宽=该行末格列+1、行内空洞补空、首行前空行产出 size-0 行，`row_index()` 给绝对行号）；数值即解即分类，SST 视图即时转存
- eFastRead 契约增强（ADR-046）：xls 快速模式由跳全部样式收窄为仅跳字体（FORMAT/XF 保留以支撑日期链），xlsx 快速模式由整跳 styles.xml 改为仅解析 numFmts+cellXfs——引擎其余 API 与语义零破坏
- 基准（`xls_bench_ro`，20000×8 数值+日期列）：ro::read 与引擎裸路径同量级（111ms vs 104ms/轮，类型化网格开销约 6%），iter_rows 75ms/轮（流式省去排序去重，最快路径）

**读取管线（`src/xls`，.xls）**

- OLE2/CFB 容器解包：FAT/DIFAT 链、ministream、目录遍历、流按尺寸自动选路
- BIFF5/BIFF8 全局与工作表解析：BOF 校验、SST（含跨 CONTINUE 状态机：字符相位/富文本 run/拼音扩展/代理对）、RK/MULRK/MULBLANK/BLANK、LABEL/LABELSST/RSTRING、FORMULA 四类结果（数值/字符串/布尔/错误）、MERGEDCELLS 区间存储（支持整行/整列合并）、COLINFO/DEFCOLWIDTH/WINDOW1/DATEMODE/CODEPAGE
- 公式读取：FORMULA rgce RPN 解码为 A1 文本（`Cell::opt_formula`），覆盖算术/比较/连接运算符（含 Excel 一元负号先于幂的优先级）、相对·绝对·R1C1 偏移引用、区域、交集/并集、字符串/布尔/错误字面量、tAttr（含 choose 跳表）/tMem 占位/宏调用名，内建函数表 190+ 项（索引 0–367，按 OpenOffice Excel 格式文档勘定）；共享公式（SHAREDFMLA）与数组公式（ARRAY）经 tExp/tTbl 延迟回填，缓存值与公式文本并存；无法识别的 token 组合优雅降级为仅保留缓存值
- 编码：UTF-16LE（代理对配对、非法码元 U+FFFD 兜底）、BIFF8 压缩串恒 Latin-1、BIFF5 按 CODEPAGE 码页解码（cp1252 查表）
- 稀疏网格存储（内存正比于实际单元格数）、单元覆写末胜语义、空表 0×0 维度
- 只读快速模式 `OpenMode::eFastRead`：跳过样式解码，实测 1.1–2.6 倍提速，双模式输出字节级一致
- 字体读取：`FontInfo`（名称/高度/粗细/颜色/属性位 italic·strike·outline·shadow/上下标/下划线/字族/字符集）+ `cell_font()` 经 XF 索引解析单元格字体

**写入管线（`src/xls`，.xls 写出）**

- BIFF8 工作簿序列化：全局流（WINDOW1/FONT/XF/BOUNDSHEET）与工作表子流（DIMENSIONS/ROW/LABEL/NUMBER/FORMULA/MERGEDCELLS/WINDOW2），MERGEDCELLS 按 1027 条/记录拆分
- 公式写出：`WriteCell::opt_formula`（带或不带前导 `=`）经词法 + 递归下降编译为 RPN，与读取共用 `src/formula` 内建函数表；FORMULA 记录按 BIFF8 布局写出（grbit 置 fAlwaysCalc|fCalcOnLoad，缓存值取 `fp8_value`，打开时由 Excel 重算）；未知函数名、悬空括号、越界引用（列 >IV、行 >65536）、字符串与公式同置一格、rgce 超 8204 字节均报 `kInvalid`
- 字体写出：`WriteFont` 列表 + `WriteCell::u2_font`（字体索引经 XF 映射），字体名 >255 码元与越界字体索引报 `kInvalid`；空字体表回落单默认 Arial（与旧版字节兼容），快速模式越界索引静默收敛到末位
- OLE2/CFB 打包：<4096 字节 ministream、常规 FAT、DIFAT（109 头部槽位 + 链式扩展）三条路径，FAT/DIFAT 不动点布局
- 文本恒写非压缩 UTF-16 内联 LABEL，Unicode 表名与单元格文本（CJK/emoji/代理对）逐字节往返
- 输入校验：列越界、合并区间倒挂、表名空/超长/非法字符/查重、内联串超 4107 码元、空工作簿

**文件加密（`src/core/crypt`，仅 .xls 读 + 写）**

- 读取带打开密码的 .xls：FILEPASS 三种方案全支持——XOR 混淆（BIFF5/8）、RC4（v1.1，MD5 派生）、RC4 CryptoAPI（SHA-1 派生，40/128 位）；`open_workbook_*` 追加 `str_password` 重载，密码错误报 `kWrongPassword`、未给密码报 `kUnsupportedEncryption`，加密流先整段解密再进原解析管线（明文区豁免：BOF/FILEPASS/InterfaceHdr/UsrExcl/FileLock/RRDInfo/RRDHead 记录头与 BOUNDSHEET lbPlyPos）
- 写入带打开密码的 .xls：`write_workbook_*` 追加 `str_password` 重载，RC4 标准加密（v1.1）——随机盐/验证子、FILEPASS 紧随全局 BOF、其余流按 1024 字节分块重键加密，全/快两种 SaveMode 均可，Excel 97+ 与 LibreOffice 可直接打开
- 摘要/流密码走 Botan（`src/third_party/botan` 最小化 amalgamation，经 `core/botan.hpp` 薄封装以隔离 `import std;` 翻译单元），密钥派生带规范已知答案向量测试；密码 1–255 个 UTF-16 码元（XOR 读取限 15），空密码写报 `kInvalid`

**质量基线**

- 156 个合成单元测试（BIFF/CFB + ZIP/OOXML + ECMA-376 加密 KAT/回环 + ro 门面类型化值/日期/迭代）+ 三编排 ctest 149/149 全绿（含加密向量/回环/错误路径用例）
- openpyxl 3.1.5 交叉对拍：xlsx 单元格/布尔/错误/合并区逐项一致，全/快两模式输出一致；msoffcrypto-tool 加密对拍：其 Agile 加密器产出的加密 xlsx 经本库解密输出与明文逐行一致，错/缺密码路径行为正确
- 加密交叉对拍：msoffcrypto-tool 独立解密本库写出的加密文件，Workbook 流与明文写出逐字节一致（lbPlyPos 位移除外）；msoffcrypto 仓库两枚真实 Excel 加密样本（XOR、RC4 CryptoAPI）解析输出与解密后明文逐行一致
- 与 xlrd 2.0.2 交叉对拍：读取结果与写出文件回读逐项 1:1 一致（含字体表/单元格字体映射/公式缓存值）
- xlwt 1.3.0 真文件公式冒烟：SUM/IF/ROUND/MAX/MIN/COUNT、一元负号、百分比、比较、字符串连接等 RPN 解码与源公式一致
- 十九轮结构化代码审查（14 维度扫描 + 边界穷举），记录见 `code_review.md`（第十九轮为 ro 门面批：#62 错误码映射错位、#63 numFmt formatCode 属性漏读两处实证缺陷修复）

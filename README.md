# LibcppXls

基于 **C++26** 的 Excel 工作簿读写库：`.xls`（OLE2/CFB 容器 + BIFF5/8 记录流）与 `.xlsx`（ZIP 容器 + OOXML XML 部件）。

- 依赖极简：标准库以 `import std;` 引入；外部代码仅 Botan 3.14 最小化裁剪（MD5/SHA-1/SHA-256/SHA-512/RC4/AES）、zlib 1.3.2.1 全量两份 vendored 副本（`src/third_party`）；XML 解析为自研 OOXML 子集 tag 级流式扫描器（ADR-0003，libxml2 2.16.0 副本留树作回滚路径不再引用）；UTF-16/Latin-1/cp1252 编码转换自研
- 错误一律以返回值传播（`std::expected`），全库无 `try`/`catch`/`throw`
- 自由函数 + 聚合 `struct` 编码，无类继承体系
- 目录即格式：`src/xls`（xls 读写，命名空间 `cppxls::xls`）、`src/xlsx`（xlsx 读+写，命名空间 `cppxls::xlsx`）、`src/core`（共享工具与数据模型）、`src/formula`（共享公式编解码）
- 工具链：llvm-mingw Clang 23 + CMake；三编排（基线 / ASan+UBSan / 硬化）零告警

## API 形态

xls 与 xlsx 入口各自独立暴露，共享同一套数据模型（`cppxls::xls::Workbook`/`Worksheet`/`Cell`）：

- `.xls` 读取：`cppxls::xls::open_workbook_file/buffer/owned`（可选 `OpenMode` 快速模式、密码）
- `.xls` 写出：`cppxls::xls::write_workbook_bytes/file`（可选 `SaveMode`、密码）
- `.xlsx` 读取：`cppxls::xlsx::open_xlsx_file/buffer/owned`，三者同一签名，首参分别为路径、内存缓冲（拷贝一份）与数据所有权（零拷贝移交），其后 `OpenMode e_mode = OpenMode::eFull`（同一 `OpenMode` 语义）与 `std::string_view str_password = {}` 均可省略；三个入口共用同一份实现，均能解密 ECMA-376 加密工作簿：数据是 zip 容器即按明文解析，否则按加密包（OLE 容器）用密码解密后进同一管线；容器嗅探 `looks_like_zip`/`looks_like_xlsx`
- `.xlsx` 打开密码：`open_xlsx_*` 与 `seq_*` 六个入口同一套规则——密码为空串（`open_xlsx_*` 亦可省略该参数）按未给密码处理；给明文工作簿传非空密码报 `kUnsupportedEncryption`，加密工作簿不给密码报 `kUnsupportedEncryption`、密码错误报 `kWrongPassword`，密码含非法 UTF-8 报 `kInvalid`（不以 U+FFFD 替换后的密码参与解密）；两个文件入口在读文件之前先校验密码，路径不存在而密码非法时同样报 `kInvalid`
- `.xlsx` 写出：`cppxls::xlsx::write_workbook_bytes/file`（`WriteWorkbook` 写侧模型：值四型 + 表名/可见性/date1904 结构必需件；`SaveMode`/密码重载随后续能力落地）
- 工作表解析统一入口：`cppxls::xls::parse_worksheet(wb, idx)`——按 `wb.b_xlsx` 自动分流到 xlsx 管线，`cell_text`/`cell_font`/行列计数等消费端对两种格式通用

## 已完成部分

**xlsx 读取管线（`src/xlsx`）**

- ZIP 容器解包：EOCD 尾部扫描、中央目录遍历、stored/deflate 两种压缩（deflate 走 zlib 裸流 `inflateInit2(-15)`）、解压后 CRC32 校验、单部件 512MB 上限防解压炸弹、ZIP64 明确报不支持、条目名大小写不敏感回落
- OOXML 部件解析：`[Content_Types].xml` Override 表、`xl/workbook.xml`（表名/顺序/可见性/activeTab/date1904）、`xl/_rels/workbook.xml.rels`（相对/绝对/`..`/百分号编码路径归一化）、`sharedStrings.xml`（含富文本 `<r>` runs 拼接、实体解码；注音段 `<rPh>` 子树是读音标注，不计入单元格文本，内联字符串 `<is>` 同此，与 openpyxl 读取一致）、`styles.xml`（fonts/numFmts/cellXfs 映射到 `FontInfo`/`FormatInfo`/`XfInfo`；快速模式 `eFastRead` 仅解析 numFmts+cellXfs、跳过字体——记录计数与体积大头，格式链保留）
- 工作表：A1 坐标解析（行至 1048576、列至 XFD）、`t` 六型（n/s/str/inlineStr/b/e）、OOXML 错误串到 BIFF 错误码映射（未知错误 0xFF）、`<f>` 公式文本（去前导 `=`）、共享公式主从回填（encode_rpn→decode_rpn_member 相对引用重锚定，BIFF 256 列外引用降级为主公式原文）、`<mergeCell>` 锚点 span、`<cols>`/`sheetFormatPr` 列宽（×256 存储惯例），`<col>` 旗标按 BIFF COLINFO 的 Grbit 位含义落 `ColInfoRec::u2_flags`——`hidden` 置 0x0001（fHidden），`customWidth` 置 0x0002（fUserSet），`bestFit` 置 0x0004（fBestFit），三者缺省均为 false
- 产出结构与 BIFF 管线逐项同构：行升序连续、行内列升序、`b_empty` 0×0 空表、稀疏网格、`cell_text`/`cell_font` 直接可用
- **顺序流式极速读取（`src/xlsx/seq.hpp`，`cppxls::xlsx::seq_open_file/buffer/owned` + `seq_sheet_next` + `seq_cell_next`）**：forward-only 游标，只许顺序消费、无随机访问。跳过网格构建（无有序 map/连续行向量）、样式、共享公式重锚定与 `</sheetData>` 之后全部内容；属性零拷贝、数值 `<v>` 即时 `from_chars` 解析不落字符串、SST 文本以 `string_view` 直读（视图有效期至下一次 `seq_*` 调用）。分层基准见上节（数值稠密 1.60×、稀疏远端 91×、SST 1.38×、富文本 1.05×），全/快语义与完整管线一致（单测覆盖）；带密码即解密打开 ECMA-376 加密工作簿，密码规则与 `open_xlsx_*` 一致
- 内存与性能基线：xlsx 打开仅持压缩包单份副本（`Workbook::sp_xlsx_zip` 缓存已解析的中央目录，多表解析零重拷）；网格构建按"deque 收集 + 稳定排序 + 重复坐标末胜去重"单遍完成（无逐格树节点分配）；ECMA-376 KDF 全程复用单一哈希器、包解密复用单一 AES 密钥表并整段批量 ECB；已知边界：`vec_rows` 连续到最大行，xlsx 尺度下远端单格最坏可致 ~32MB 空 RowData（与 BIFF 语义对齐的既定权衡）；xlsx 路径下 `vec_stream` 为空
- XML 解析为自研 OOXML 子集 tag 级流式扫描器（`core/xml.hpp` 拉取事件模型，ADR-0003、ADR-0008），按 XML 1.0 校验：文本与属性值逐码点校验 UTF-8 与 `Char`（非法 UTF-8、控制字符、U+FFFE/U+FFFF，原始字节与字符引用同拒），CDATA 内容同此；注释内容须为 `Char` 且不含 `--`；处理指令须有合法的目标名（保留名 `xml` 不分大小写拒）且内容须为 `Char`；XML 声明须合于 XMLDecl（`version` 为 `1.` 后接数字，`encoding` 只接受 UTF-8 的各写法，`standalone` 只接受 `yes`/`no`）；属性之间须有空白。重复属性/闭标签栈匹配/文本 `]]>`/根外 CDATA/根后杂质/未定义实体/DOCTYPE 拒；根后的注释与处理指令放行；数字字符引用按码点是否属于 `Char` 判定；元素与属性的名字按码点查 XML 1.0 表（名字内非法 UTF-8 拒），名字原始字节数上限 50000；限定名在前缀已由作用域内的 `xmlns` 声明绑定（或为保留前缀 `xml`）时取本地部分，否则整段作为名字，与 libxml2 一致；EOL 规范化只作用于原始文档里的 CRLF/CR（`&#13;` 读出回车），属性值空白按 XML 1.0 折算（CRLF 折成一个空格）；错误映射 `kParse` 携带字节偏移。与 libxml2 xmlReader 对拍（ADR-0008）：607 个夹具、68991 个截断切点、三档基准语料各 22 个部件，分歧只剩 DOCTYPE 与非 UTF-8 编码两类，另登记三处 libxml2 偏离规范的零星差别；对完整管线与 seq 双路径生效（dense −35%/−43%，sst −64%，rich −66%）
- **xlsx 加密读取（ECMA-376，`core/ooxml_crypt`）**：OLE 容器（EncryptionInfo + EncryptedPackage 流）+ 密码解密为 zip 后进原 xlsx 管线。Agile（4.4，Excel 2010+：SHA-1/256/512 KDF + AES-128/192/256 CBC 分段解密，段 IV = H(keySalt + u32le(i))）与 Standard（3.x/4.2，Excel 2007：SHA-1 50000 迭代 + X.2 扩展 + AES-ECB）两代全支持；块密钥、迭代序（H(u32le(i)+h)）与 msoffcrypto-tool 逐字节一致，已知答案向量内置于单测；`open_xlsx_file/buffer/owned` 三个入口与 seq 入口均可打开加密工作簿，密码错误报 `kWrongPassword`、未给密码报 `kUnsupportedEncryption`、Extensible（4.3）报不支持
- 边界：xlsx 跨表引用公式按原文保留；Agile 数据完整性 HMAC 校验跳过（可选字段）

**写出管线（`src/xlsx`，.xlsx 写出一期·仅值）**

- 值四型：数值（`to_chars` 最短往返表示）、字符串（inlineStr 单元格现场内联，规范五实体转义 + `xml:space="preserve"` 保留首尾空白）、布尔（`t="b"`）、错误（`t="e"`，BIFF 错误码↔OOXML 错误串双向映射）；写侧模型无公式字段——公式格由消费方落缓存值
- 结构必需件：表名 / 可见性（visible/hidden/veryHidden）/ `date1904` / 最小 styles 骨架（1 font + 1 cellXf）；`docProps` 不写
- ZIP 打包自研构造：本地头 + 中央目录 + EOCD 全量生成，逐部件 deflate（zlib 裸流 -15 窗口，与读侧 `inflateInit2(-15)` 对偶；压缩不利自动回落 stored）+ CRC32 + 固定 DOS 时间戳
- 校验门（一律 `kInvalid`，物理可开性优先）：空工作簿；表名空/超 31 字符（按码点）/禁则字符 `[]:*?/\` 与控制符/首尾 `'`/查重（不区分大小写）/非法 UTF-8；可见性越界；行 ≥1048576 / 列 ≥16384；非有限数值（含布尔格）；字符串含 XML 1.0 非法控制字符（`\t\n\r` 除外）或非法 UTF-8 序列（过长编码/代理区/截断/裸续字节）；字符串超 32767 字符（按码点计，CJK 不误伤）；未知错误码；重复单元格坐标（稳定排序后相邻判重）
- 跨格式转换为免费副产品：xls 读入的模型直接经 xlsx 写出落盘（共享数据模型）

**读取管线（`src/xls`，.xls）**

- OLE2/CFB 容器解包：FAT/DIFAT 链、ministream、目录遍历、流按尺寸自动选路
- BIFF5/BIFF8 全局与工作表解析：BOF 校验、SST（含跨 CONTINUE 状态机：字符相位/富文本 run/注音扩展/代理对）、RK/MULRK/MULBLANK/BLANK、LABEL/LABELSST/RSTRING、FORMULA 四类结果（数值/字符串/布尔/错误）、MERGEDCELLS 区间存储（支持整行/整列合并）、COLINFO/DEFCOLWIDTH/WINDOW1/DATEMODE/CODEPAGE
- 公式读取：FORMULA rgce RPN 解码为 A1 文本（`Cell::opt_formula`），覆盖算术/比较/连接运算符（含 Excel 一元负号先于幂的优先级）、相对·绝对·R1C1 偏移引用、区域、交集/并集、字符串/布尔/错误字面量、tAttr（含 choose 跳表）/tMem 占位/宏调用名，内建函数表 190+ 项（索引 0–367，按 OpenOffice Excel 格式文档勘定）；共享公式（SHAREDFMLA）与数组公式（ARRAY）经 tExp/tTbl 延迟回填，缓存值与公式文本并存；无法识别的 token 组合优雅降级为仅保留缓存值
- 编码：UTF-16LE（代理对配对、非法码元 U+FFFD 兜底）、BIFF8 压缩串恒 Latin-1、BIFF5 按 CODEPAGE 码页解码（cp1252 查内置码表；其余码页在 Windows 上走系统码页转换，非法字节出一个 U+FFFD 且不吞掉后续字节；非 Windows 平台回落 Latin-1，ADR-0007）
- 稀疏网格存储（内存正比于实际单元格数）、单元覆写末胜语义、空表 0×0 维度；行上界取实际出现的单元格、ROW 记录与合并区的最大行号，列上界取单元格与合并区的最大列号，DIMENSIONS 记录不参与，缺失或声明的范围与实际单元格不符时单元格照常读出，与 xlrd 一致（[MS-XLS] 2.1.7.20.5 把 Dimensions 列为工作表子流的必选记录，但读取方对不合规文件的处理规范未作规定）；只有 ROW 记录、没有单元格的表本库计为非空并按 ROW 行号给出行数，xlrd 为 0×0，见 ARCHITECTURE 第六节
- 只读快速模式 `OpenMode::eFastRead`：跳过字体解码（FORMAT/XF 保留，格式链完整），实测 1.1–2.6 倍提速，双模式单元格数据一致
- 字体读取：`FontInfo`（名称/高度/粗细/颜色/属性位 italic·strike·outline·shadow/上下标/下划线/字族/字符集）+ `cell_font()` 经 XF 索引解析单元格字体

**写入管线（`src/xls`，.xls 写出）**

- BIFF8 工作簿序列化：全局流（WINDOW1/FONT/XF/BOUNDSHEET）与工作表子流（DIMENSIONS/ROW/LABEL/NUMBER/FORMULA/MERGEDCELLS/WINDOW2），MERGEDCELLS 按 1027 条/记录拆分
- 公式写出：`WriteCell::opt_formula`（带或不带前导 `=`）经词法 + 递归下降编译为 RPN，与读取共用 `src/formula` 内建函数表；FORMULA 记录按 BIFF8 布局写出（grbit 置 fAlwaysCalc|fCalcOnLoad，缓存值取 `fp8_value`，打开时由 Excel 重算）
- 字体写出：`WriteFont` 列表 + `WriteCell::u2_font`（字体索引经 XF 映射）；空字体表回落单默认 Arial（索引 0，与旧版字节兼容）；字体索引越界在 `eFull` 下报 `kInvalid`（空表时非零索引同拒），`eFastWrite` 下静默收敛到末位
- OLE2/CFB 打包：<4096 字节 ministream、常规 FAT、DIFAT（109 头部槽位 + 链式扩展）三条路径，FAT/DIFAT 不动点布局
- 文本恒写非压缩 UTF-16 内联 LABEL，Unicode 表名与单元格文本（CJK/emoji/代理对）逐字节往返；写侧字符串一律按合法 UTF-8 解释，非法序列不再以 U+FFFD 替换后落盘
- `SaveMode`：`eFull` 执行下列全部校验；`eFastWrite` 只跳过「仅 `eFull` 生效」一组，并要求单元格已按（行，列）升序（否则 `kInvalid`），合法输入下两种模式写出字节一致
- 校验门，两种 `SaveMode` 均生效（一律 `kInvalid`）：空工作簿；表数 > 255；字体数 > 4096；表名空或超 31 个 UTF-16 码元；字体名超 255 码元；行号 > 65535 或列号 > 255（单元格与合并区，BIFF8 至多 65536 行 × 256 列）；合并区数 > 4096；内联串超 4107 个 UTF-16 码元（单记录体 8224 字节上界）；工作簿流偏移超 32 位（约 4 GiB，BOUNDSHEET 流位置定宽）；公式文本超 8192 字节（去前导 `=` 后）、嵌套超 128 层、字符串字面量超 255 码元、rgce 超 8204 字节、FORMULA 记录体超 8224 字节，以及公式编译失败（未知函数名或标识符、实参个数不符、悬空括号、区域倒挂或残缺、非法字符、未闭合字符串字面量、未知错误字面量、越界引用（列 > IV、行 > 65536）、空公式、尾部残余输入）；表名、字体名、单元格文本、公式文本与密码含非法 UTF-8（过长编码、代理区、超 U+10FFFF、截断、裸续字节）
- 校验门，仅 `eFull` 生效（`eFastWrite` 跳过，由调用方保证）：合并区倒挂或相互重叠（含重复）；单元格字体索引越界；同一单元格同时给出字符串与公式；表名含禁则字符 `:\/?*[]`、NUL、0x03 或首尾单引号；表名查重（不区分大小写，ASCII 字母折叠，与 xlsx 写侧一致）

**文件加密（`src/core/crypt`，仅 .xls 读 + 写）**

- 读取带打开密码的 .xls：FILEPASS 三种方案全支持——XOR 混淆（BIFF5/8）、RC4（v1.1，MD5 派生）、RC4 CryptoAPI（SHA-1 派生，40/128 位）；`open_workbook_*` 追加 `str_password` 重载，密码错误报 `kWrongPassword`、未给密码报 `kUnsupportedEncryption`、密码长度超出方案合法范围或含非法 UTF-8 报 `kInvalid`（空串仍视为未给密码），加密流先整段解密再进原解析管线（明文区豁免：BOF/FILEPASS/InterfaceHdr/UsrExcl/FileLock/RRDInfo/RRDHead 记录头与 BOUNDSHEET lbPlyPos）
- 写入带打开密码的 .xls：`write_workbook_*` 追加 `str_password` 重载，RC4 标准加密（v1.1）——随机盐/验证子、FILEPASS 紧随全局 BOF、其余流按 1024 字节分块重键加密，全/快两种 SaveMode 均可，Excel 97+ 与 LibreOffice 可直接打开；密码先过 UTF-8 合法性校验，非法序列报 `kInvalid`，不以 U+FFFD 替换后的密码加密
- 摘要/流密码走 Botan（`src/third_party/botan` 最小化 amalgamation，经 `core/botan.hpp` 薄封装以隔离 `import std;` 翻译单元），密钥派生带规范已知答案向量测试；密码长度以 UTF-16 码元计：写出须 1–255 个码元，空密码、超长或非法 UTF-8 一律 `kInvalid`；读取侧 XOR 方案限 1–15 个码元，超出即属参数错误报 `kInvalid`（空串经 `open_workbook_*` 视为未给密码），长度合法而验证不过才是 `kWrongPassword`

**读管线分层基准（`Test/bench_xlsx.cpp` → `xls_bench_xlsx`，issue #1/#2）**

- 三形态合成语料 × 三档位（S/M/L），xlsx 与 xls 出自同一逻辑网格（`Test/synth.hpp`：大 SST / 稀疏远端单格 / 富文本 runs / 数值稠密对照；xlsx 侧部件 deflate 压缩，xls 侧手工 BIFF SST 链（串内容不超过 0xFF 的以压缩形态写出，富文本条目保留富文本位，超出 0xFF 才用 16 位形态）+ `build_cfb` 打包；`bench_corpus` 单测保证双格式×双路径语义逐值一致，并断言 xls 侧 SST 条目为压缩形态；稀疏形态 M/L 档行上限随格式各取其限——xlsx 1048576 / xls 65536，仅 S 档行网格跨格式同构）
- 分层计时（预热 1 轮取 N 轮最小值，各 pass 语料副本在计时区外备好）：容器解包（zip 中央目录+inflate+CRC / OLE FAT+流抽取）→ XML 扫描（tag 级节点步进 delta；属性读取与取值语义不计入、归入下一层）→ 网格+语义（完整管线总耗 − 上一 pass）；seq 流式与完整管线各自报时（seq 单程计，逐格层 = 整程 − open）
- 基线数字（2026-11 本机，llvm-mingw Clang 23 -O2，仅供相对比较，`xls_bench_xlsx 3` 实测）：

| xlsx 语料（L 档） | 容器 | XML 扫描（步进下界） | 网格+语义 | full 总耗 | seq 总耗 | full/seq |
|---|---|---|---|---|---|---|
| dense 320k 格 | 8.0 ms (6%) | 53.9 ms (43%) | 63.8 ms (51%) | 125.7 ms | 78.6 ms | 1.60× |
| sst 524k 格/262k 串 | 20.2 ms (7%) | 137.3 ms (49%) | 122.7 ms (44%) | 280.2 ms | 203.6 ms | 1.38× |
| sparse 256 远端格 | ~0 | 0.1 ms | 9.0 ms (99%) | 9.1 ms | 0.1 ms | 91× |
| rich 32k 格/262k runs | 6.1 ms (8%) | 50.2 ms (69%) | 16.7 ms (23%) | 73.0 ms | 69.2 ms | 1.05× |

| xls 语料（L 档） | 容器（OLE） | BIFF 记录扫描 | 网格+语义 | full 总耗 | fast open |
|---|---|---|---|---|---|
| dense 320k 格 | 3.1 ms (9%) | 0.3 ms (1%) | 30.8 ms (90%) | 34.2 ms | 2.9 ms |
| sst 524k 格/262k 串 | 11.4 ms (9%) | 1.1 ms (1%) | 110.4 ms (90%) | 122.8 ms | 73.9 ms |
| sparse 256 远端格 | ~0 | ~0 | 0.9 ms | 0.9 ms | ~0 |
| rich 32k 格 | 3.0 ms (14%) | 0.1 ms (0%) | 18.4 ms (86%) | 21.5 ms | 17.6 ms |

- seq 语义层微优化批（#7 落地，契约内）：`<v>` 取值与四型分派合一（文本节点视图就地解析后才推进游标，数值/索引/布尔/错误路径零字符串物化，仅 t="str" 落 scratch）、SST 预载按 uniqueCount 预留（上限 1M 防恶意声明 OOM）、fn_read_text 首文本按全值 reserve——sst L seq 总耗 603→562 ms（−7%），dense 持平；#7 实测：SST 视图转储与 A1 解析非热点（≤1.6%），attr_pick3 恰在止损线暂缓
- 扫描器替换批（ADR-0003）：core XML 接缝换自研 tag 级扫描器——同机同态 A/B 复测（KDF 计时为机器状态对照）：xlsx 完整管线 dense −35% / sst −41% / rich −45%，seq 流式 dense −43% / sst −44% / rich −47%，稀疏远端 seq 提速比 49×→91×；扫描器对拍（libxml 事件流 + 488 截断切点判集）零分歧
- 网格微层批：排序快路径（文档序非降序时免 stable_sort/免指针间接层，乱序回退原路径）+ deque→vector + 全程移动语义 + SST 预载 uniqueCount 预留/read_text 首文本预留移植到完整管线；同态 A/B 实测收益在噪声内（<止损线 5%），按结构性更优保留并就此收束 xlsx 完整管线微层——剩余耗时为扫描器步进与取值语义本身
- xls 读批（#5 排序落地）：read_xl_string 的 16 位形态段 ASCII 快路径——判定是高字节为零且低字节小于 0x80 的连续码元一次性放行，Latin-1 区（U+0080–U+00FF）的码元回退逐码元双字节路径，字节等价输出，同串内 ASCII/CJK/代理对切换由 xls_sst_mixed_ascii 锁定；当时在 16 位形态的合成语料上测得 SST 解码桶 −24%（28.0→21.4 ms）、sst L 总耗 −4.4%（低于止损线，按严格更少工作保留）。xls 侧热点定谳（TSC 分桶）：SST 解码为唯一单点（37%→30%），sheet 层为融合的记录体解码+存储成本（无单点），记录头步进 ≤12%，网格 fn_store 已是快路径形态——当时的结论是 xls 微层就此收束
- xls 读批（issue #19，压缩段快路径与基准语料修正）：真实 Excel 写出的 .xls 里 SST 的纯 ASCII 串用压缩形态承载（仓库夹具实测 18/18，样本为 18 串英文文本、产出程序为间接判断），上条的 16 位形态快路径对真实文件的 SST 不触发，所测收益只对当时的合成语料成立——基准语料 xls 侧 SST 恒写 16 位形态是偏离真实的。本批两处修正：①基准语料 xls 侧 SST 改为压缩形态（内容不超过 0xFF 的串一律压缩，`bench_corpus` 断言条目标志；16 位形态快路径保留，字体名等多为 16 位形态的串仍走它）；②read_xl_string 压缩形态段新增批量快路径——连续的小于 0x80 的字节一次追加，0x80–0xFF 仍按 Latin-1 出双字节，与逐字节路径字节等价，由 xls_sst_compressed_batch 锁定（空串、纯 ASCII、首尾非 ASCII、0x7F/0x80/0xFF 边界、Latin-1 夹 ASCII、跨 CONTINUE、富文本 run 与注音扩展、LABEL/STRING 跨 CONTINUE，以及 600 条随机串按随机切分与每段随机形态同逐字节路径对拍）。实测（基线编排，sst L，同一份压缩形态语料上「压缩段无快路径」对「有快路径」，三个程序在同一时段轮转交错，毫秒，中位数）——取 5 轮最小、各 6 次：full 总耗 60.2→49.5（−17.9%），open 34.1→22.6（−33.7%），sheets 26.1→26.4；取 8 轮最小、各 4 次：full 总耗 52.9→42.6（−19.4%），open 30.4→18.9（−37.8%）；两组里无快路径与有快路径的取值范围互不重叠，dense L 总耗与 KDF 计时为对照未见漂移。语料形态改变前后并列（口径不同，语料形态变了）：旧 16 位形态语料 55.7 / 51.2 ms，新压缩形态语料 49.5 / 42.6 ms；压缩形态若不加快路径是 60.2 / 52.9 ms，不比旧语料快——逐字节路径每字节一次调用，而 16 位形态早有 ASCII 快路径。上表 xls sst 与 rich 两行仍是改前 16 位形态语料的数字，待整体重测回填。适用条件：两条快路径都只加速纯 ASCII 的连续段，Latin-1 与 CJK 稠密的串仍走各自的逐码元路径，收益随 ASCII 占比而定
- 基线结论（后续优化票的判定依据）：xlsx 侧 XML 逐节点步进占 43–69%（纯步进下界，属性读取/取值语义另计在网格+语义层），为第一热点；容器解包 3–5%（#4 inflate 裁决的优化上限受限）；稀疏远端单格 seq 已 49× 领先（网格物化是完整管线专属成本）；SST 形态 open（共享串预载）占两路径总耗 ~22–27%，是 sst/rich 语料下的共同大头；xls 侧 BIFF 记录头扫描近零成本（≤1%），耗时集中于记录体解码+网格构建（~90%），容器 ~9%（dense L 20.3 ms，同规模 xlsx 125.7 ms）

**质量基线**

- 176 个合成单元测试（BIFF/CFB + ZIP/OOXML + ECMA-376 加密 KAT/回环 + xlsx 写出回环/四型/结构/校验门/跨格式 + 基准语料双格式×双路径对拍（含 xls 侧 SST 压缩形态断言） + XML 扫描器门用例/XML 1.0 符合性用例（名字符表、CDATA 字符、字符引用回车、属性 CRLF 折算）/XML 嵌套深度上限用例/XML 放行面用例（文本与属性值的 UTF-8 与 `Char`、注释、处理指令、XML 声明、根后 Misc、名字上限、数字字符引用、限定名取值）/xlsx 读取语义用例（列旗标 hidden/customWidth/bestFit、注音段不计入单元格文本——共享字符串与内联字符串两种宿主） + BIFF5 码页用例（cp936 / cp1251 / cp1252 解码、非法字节 U+FFFD、公式串字面量与跨 CONTINUE 续接） + 未排序/重复坐标网格 + SST 混合段解码 + SST 压缩段批量快路径（边界集、跨 CONTINUE、富文本 run 与注音扩展、随机串对拍） + xls 维度记录用例（缺 DIMENSIONS、行列上界偏小、声明为零、记录体残缺、位置在单元格之后） + xls 写出行列上限/UTF-8 校验门/大小写查重/密码长度错误码/空字体表索引 + xls 读侧密码 UTF-8 门 + xlsx 三打开入口加密用例矩阵/密码 UTF-8 门（含 seq 三入口））+ 三编排 ctest 全绿（含加密向量/回环/错误路径用例，以及与 xlrd 的合成对拍：DIMENSIONS 缺失、行或列上界偏小、声明偏大四种形态逐格并比行列数，只有 ROW 记录的形态只比单元格值）
- openpyxl 3.1.5 交叉对拍：xlsx 单元格/布尔/错误/合并区逐项一致，全/快两模式输出一致；xlsx 写出产物经 openpyxl 读取逐值一致（含 Unicode/转义/布尔/错误串/隐藏表）；msoffcrypto-tool 加密对拍：其 Agile 加密器产出的加密 xlsx 经本库解密输出与明文逐行一致，错/缺密码路径行为正确
- 加密交叉对拍：msoffcrypto-tool 独立解密本库写出的加密文件，Workbook 流与明文写出逐字节一致（lbPlyPos 位移除外）；msoffcrypto 仓库两枚真实 Excel 加密样本（XOR、RC4 CryptoAPI）解析输出与解密后明文逐行一致
- 与 xlrd 2.0.2 交叉对拍：单元格值、类型、合并区、字体表/单元格字体映射/公式缓存值与写出文件回读逐项 1:1 一致；行列计数的取值口径与 xlrd 有一处已知差异（只有 ROW 记录的表），见 ARCHITECTURE 第六节
- xlwt 1.3.0 真文件公式冒烟：SUM/IF/ROUND/MAX/MIN/COUNT、一元负号、百分比、比较、字符串连接等 RPN 解码与源公式一致
- 十九轮结构化代码审查（14 维度扫描 + 边界穷举），记录见 `code_review.md`（第十九轮为 ro 门面批：#62 错误码映射错位、#63 numFmt formatCode 属性漏读两处实证缺陷修复）

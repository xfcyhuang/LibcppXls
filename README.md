# LibcppXls

基于 **C++26** 的 Excel 二进制格式（`.xls`，OLE2/CFB 容器 + BIFF5/8 记录流）读写库。

- 依赖极简：标准库以 `import std;` 引入；唯一外部代码为 Botan 3.14 最小化裁剪副本（仅 MD5/SHA-1/RC4 三算法，`src/third_party/botan`，Simplified BSD）；UTF-16/Latin-1/cp1252 编码转换自研
- 错误一律以返回值传播（`std::expected`），全库无 `try`/`catch`/`throw`
- 自由函数 + 聚合 `struct` 编码，无类继承体系
- 工具链：llvm-mingw Clang 23 + CMake；三编排（基线 / ASan+UBSan / 硬化）零告警

## 已完成部分

**读取管线（`src/reader`）**

- OLE2/CFB 容器解包：FAT/DIFAT 链、ministream、目录遍历、流按尺寸自动选路
- BIFF5/BIFF8 全局与工作表解析：BOF 校验、SST（含跨 CONTINUE 状态机：字符相位/富文本 run/拼音扩展/代理对）、RK/MULRK/MULBLANK/BLANK、LABEL/LABELSST/RSTRING、FORMULA 四类结果（数值/字符串/布尔/错误）、MERGEDCELLS 区间存储（支持整行/整列合并）、COLINFO/DEFCOLWIDTH/WINDOW1/DATEMODE/CODEPAGE
- 公式读取：FORMULA rgce RPN 解码为 A1 文本（`Cell::opt_formula`），覆盖算术/比较/连接运算符（含 Excel 一元负号先于幂的优先级）、相对·绝对·R1C1 偏移引用、区域、交集/并集、字符串/布尔/错误字面量、tAttr（含 choose 跳表）/tMem 占位/宏调用名，内建函数表 190+ 项（索引 0–367，按 OpenOffice Excel 格式文档勘定）；共享公式（SHAREDFMLA）与数组公式（ARRAY）经 tExp/tTbl 延迟回填，缓存值与公式文本并存；无法识别的 token 组合优雅降级为仅保留缓存值
- 编码：UTF-16LE（代理对配对、非法码元 U+FFFD 兜底）、BIFF8 压缩串恒 Latin-1、BIFF5 按 CODEPAGE 码页解码（cp1252 查表）
- 稀疏网格存储（内存正比于实际单元格数）、单元覆写末胜语义、空表 0×0 维度
- 只读快速模式 `OpenMode::eFastRead`：跳过样式解码，实测 1.1–2.6 倍提速，双模式输出字节级一致
- 字体读取：`FontInfo`（名称/高度/粗细/颜色/属性位 italic·strike·outline·shadow/上下标/下划线/字族/字符集）+ `cell_font()` 经 XF 索引解析单元格字体

**写入管线（`src/writer`）**

- BIFF8 工作簿序列化：全局流（WINDOW1/FONT/XF/BOUNDSHEET）与工作表子流（DIMENSIONS/ROW/LABEL/NUMBER/FORMULA/MERGEDCELLS/WINDOW2），MERGEDCELLS 按 1027 条/记录拆分
- 公式写出：`WriteCell::opt_formula`（带或不带前导 `=`）经词法 + 递归下降编译为 RPN，与读取共用 `src/formula` 内建函数表；FORMULA 记录按 BIFF8 布局写出（grbit 置 fAlwaysCalc|fCalcOnLoad，缓存值取 `fp8_value`，打开时由 Excel 重算）；未知函数名、悬空括号、越界引用（列 >IV、行 >65536）、字符串与公式同置一格、rgce 超 8204 字节均报 `kInvalid`
- 字体写出：`WriteFont` 列表 + `WriteCell::u2_font`（字体索引经 XF 映射），字体名 >255 码元与越界字体索引报 `kInvalid`；空字体表回落单默认 Arial（与旧版字节兼容），快速模式越界索引静默收敛到末位
- OLE2/CFB 打包：<4096 字节 ministream、常规 FAT、DIFAT（109 头部槽位 + 链式扩展）三条路径，FAT/DIFAT 不动点布局
- 文本恒写非压缩 UTF-16 内联 LABEL，Unicode 表名与单元格文本（CJK/emoji/代理对）逐字节往返
- 输入校验：列越界、合并区间倒挂、表名空/超长/非法字符/查重、内联串超 4107 码元、空工作簿

**文件加密（`src/core/crypt`，读 + 写）**

- 读取带打开密码的 .xls：FILEPASS 三种方案全支持——XOR 混淆（BIFF5/8）、RC4（v1.1，MD5 派生）、RC4 CryptoAPI（SHA-1 派生，40/128 位）；`open_workbook_*` 追加 `str_password` 重载，密码错误报 `kWrongPassword`、未给密码报 `kUnsupportedEncryption`，加密流先整段解密再进原解析管线（明文区豁免：BOF/FILEPASS/InterfaceHdr/UsrExcl/FileLock/RRDInfo/RRDHead 记录头与 BOUNDSHEET lbPlyPos）
- 写入带打开密码的 .xls：`write_workbook_*` 追加 `str_password` 重载，RC4 标准加密（v1.1）——随机盐/验证子、FILEPASS 紧随全局 BOF、其余流按 1024 字节分块重键加密，全/快两种 SaveMode 均可，Excel 97+ 与 LibreOffice 可直接打开
- 摘要/流密码走 Botan（`src/third_party/botan` 最小化 amalgamation，经 `core/botan.hpp` 薄封装以隔离 `import std;` 翻译单元），密钥派生带规范已知答案向量测试；密码 1–255 个 UTF-16 码元（XOR 读取限 15），空密码写报 `kInvalid`

**质量基线**

- 83 个合成 BIFF/CFB 单元测试 + 三编排 ctest 88/88 全绿（含加密向量/回环/错误路径用例）
- 加密交叉对拍：msoffcrypto-tool 独立解密本库写出的加密文件，Workbook 流与明文写出逐字节一致（lbPlyPos 位移除外）；msoffcrypto 仓库两枚真实 Excel 加密样本（XOR、RC4 CryptoAPI）解析输出与解密后明文逐行一致
- 与 xlrd 2.0.2 交叉对拍：读取结果与写出文件回读逐项 1:1 一致（含字体表/单元格字体映射/公式缓存值）
- xlwt 1.3.0 真文件公式冒烟：SUM/IF/ROUND/MAX/MIN/COUNT、一元负号、百分比、比较、字符串连接等 RPN 解码与源公式一致
- 十一轮结构化代码审查（14 维度扫描 + 边界穷举），记录见 `code_review.md`

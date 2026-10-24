# LibcppXls

基于 **C++26** 的 Excel 二进制格式（`.xls`，OLE2/CFB 容器 + BIFF5/8 记录流）读写库。

- 零第三方依赖：标准库以 `import std;` 引入，UTF-16/Latin-1/cp1252 编码转换自研
- 错误一律以返回值传播（`std::expected`），全库无 `try`/`catch`/`throw`
- 自由函数 + 聚合 `struct` 编码，无类继承体系
- 工具链：llvm-mingw Clang 23 + CMake；三编排（基线 / ASan+UBSan / 硬化）零告警

## 已完成部分

**读取管线（`src/reader`）**

- OLE2/CFB 容器解包：FAT/DIFAT 链、ministream、目录遍历、流按尺寸自动选路
- BIFF5/BIFF8 全局与工作表解析：BOF 校验、SST（含跨 CONTINUE 状态机：字符相位/富文本 run/拼音扩展/代理对）、RK/MULRK/MULBLANK/BLANK、LABEL/LABELSST/RSTRING、FORMULA 四类结果（数值/字符串/布尔/错误）、MERGEDCELLS 区间存储（支持整行/整列合并）、COLINFO/DEFCOLWIDTH/WINDOW1/DATEMODE/CODEPAGE
- 编码：UTF-16LE（代理对配对、非法码元 U+FFFD 兜底）、BIFF8 压缩串恒 Latin-1、BIFF5 按 CODEPAGE 码页解码（cp1252 查表）
- 稀疏网格存储（内存正比于实际单元格数）、单元覆写末胜语义、空表 0×0 维度
- 只读快速模式 `OpenMode::eFastRead`：跳过样式解码，实测 1.1–2.6 倍提速，双模式输出字节级一致

**写入管线（`src/writer`）**

- BIFF8 工作簿序列化：全局流（WINDOW1/FONT/XF/BOUNDSHEET）与工作表子流（DIMENSIONS/ROW/LABEL/NUMBER/MERGEDCELLS/WINDOW2），MERGEDCELLS 按 1027 条/记录拆分
- OLE2/CFB 打包：<4096 字节 ministream、常规 FAT、DIFAT（109 头部槽位 + 链式扩展）三条路径，FAT/DIFAT 不动点布局
- 文本恒写非压缩 UTF-16 内联 LABEL，Unicode 表名与单元格文本（CJK/emoji/代理对）逐字节往返
- 输入校验：列越界、合并区间倒挂、表名空/超长/非法字符/查重、内联串超 4107 码元、空工作簿

**质量基线**

- 61 个合成 BIFF/CFB 单元测试 + 三编排 ctest 65/65 全绿
- 与 xlrd 2.0.2 交叉对拍：读取结果与写出文件回读逐项 1:1 一致
- 八轮结构化代码审查（14 维度扫描 + 边界穷举），记录见 `code_review.md`

# 自研理由重新落档；不引入 Boost

ADR-0002 把旧 ADR 表整表删除且不迁移，`cpp26.md` 要求的「自研须写明为何 std / Boost 均不适用」随之从活文档消失。本决定把这些理由按现状重新落档，并明确：本项目不引入 Boost，即使纯头组件。Boost 一列为一轮逐项实测（Boost 1.92）的结论。

| 自研项 | std 为何不够 | Boost 为何不适用 |
|---|---|---|
| UTF-16 ↔ UTF-8 转换 | `wstring_convert` 于 C++26 移除、`codecvt` 弃用 | `nowide::utf::convert_string` 遇非法序列出一个 U+FFFD 并吞掉后一个合法字符（`E4 B8 41` 只剩 FFFD），与「只替换非法码元」的契约不符；替换字符只能是编译期宏 |
| base64 解码 | 无 | archive 迭代器在填充后带换行或遇非法字符时抛异常且越界读（ASan 证实）；beast 不校验、静默截断 |
| ZIP 容器解包与打包 | 无（压缩本身走 zlib） | 无对应能力 |
| A1 坐标解析、公式 RPN ↔ A1 文本编解码 | 无 | 无该格式的现成实现；Spirit 是通用解析器生成框架，不属现成组件 |
| `_rels` 部件引用归一化 | 无 | `boost::url` 在 1.92 需链接编译库，且是网络 URL 语义——38 例中 15 例与包内部件引用不同 |
| XML 实体解码与转义 | 无 | `xml_unescape` 不解数字引用；转义虽等价，但 20 行函数换来 60 个头文件 |
| UTF-8 合法性校验 | 无 | 无直接工具 |
| cp1252 码表 | 无码页转换能力 | Nowide 无码页接口（BIFF5 其余码页见 ADR-0007） |
| 小端读写助手 | 只有原语（`memcpy`、`byteswap`、`endian`），集中的助手是薄封装，内部实现改用 std 原语 | std 已覆盖，不引入 `boost::endian` |
| 手写用例调度（不引入 Catch2 / GTest） | `cpp26.md` 对测试框架是推荐而非强制 | 同左 |

Botan 薄封装是 C ABI 垫层：摘要句柄是不完整类型 `HashCtx` 加 `std::unique_ptr`（删除器 `HashCtxFree` 只含 `operator()`），Botan 对象只出现在垫层的完整定义里，调用方只见到 `cppxls::core::HashHandle`；算法种类是枚举 `HashKind`，创建、更新、取摘要各只有一个入口（`hash_new`、`hash_update`、`hash_final`），种类到算法名与摘要长度放在垫层的一张表里——新增一种摘要只改 `core.cppm` 的 `HashKind` 与 `botan.cpp` 的表各一处；表尾的静态断言锁住表的行数与最后一个成员的序号，在中间插入成员、改动取值、只加表行不加成员三种情形都会编译失败，在末尾加成员却忘了加表行的情形拦不住。AES 与 RC4 的句柄同法（issue #36）：不完整类型 `AesCtx`、`Rc4Ctx` 加 `std::unique_ptr`（删除器只含 `operator()`），创建与使用各只有一个入口，原先在工厂函数返回值处交出裸指针 `void*` 的 `cppxls::core::botanc` 命名空间撤下；库内资源一律 `unique_ptr`。

## Considered Options

- 逐项换 Boost：拒绝——能等价替换的只有小端读写与 XML 转义，而前者 std 自己就能覆盖
- 维持理由缺失：拒绝——规范硬性要求自研理由写入架构文件

## Consequences

- README 的「外部代码仅 Botan 与 zlib」保持（libxml2 下架见 ADR-0008）
- std 已覆盖的手写实现改用 std；相邻去重除外——`std::unique` 保留首个，本库是末胜语义

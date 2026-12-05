# BIFF5 码页：cp1252 保留码表，其余码页走 Windows 码页转换

BIFF5 的 8 位字符串按 CODEPAGE 记录解码。cp1252 继续用内置码表（确定性强、不依赖系统）；其余码页（cp936、cp1251 等）改用 Win32 `MultiByteToWideChar`，非法字节出一个 U+FFFD 且不吞掉后续字节。此前其余码页一律回落 Latin-1，中文、西里尔文文件乱码（已登记的遗留缺口，本决定销案）。解出的 UTF-16 接入既有的 UTF-16→UTF-8 路径，不另写一套转换。

非法字节的定位由本库完成：`MultiByteToWideChar` 不带 `MB_ERR_INVALID_CHARS` 时孤立前导字节静默变问号，或被当成合法双字节而吞掉后面的字节（实测 cp936 的 `81 20` 只剩一个问号）；带该标志时只报整段成败、不给位置。做法是先带该标志整段试转，合法则一次转完（正常串零额外成本）；不合法时在每个位置按该码页的最大字符长度从长到短试转，第一个成功的长度即该字符，全败出一个 U+FFFD 并前进一个字节——合法双字节不被拆坏，坏前导字节后面的 ASCII 照常解出。

## Considered Options

- 维持只支持 cp1252：拒绝——中文等码页的文件是真实负载
- Boost.Nowide：不可用——没有码页接口
- Boost.Locale：需编译 boost_locale 与 ICU，违背零 Boost（ADR-0005）
- 非法字节直接报 `kParse`：拒绝——解码层对非法码元的一贯做法是替换，孤立代理项同样出 U+FFFD
- 不带 `MB_ERR_INVALID_CHARS`、由系统替换非法字节：拒绝——替换吞掉后面的字节，不满足「不吞掉后续字节」

## Consequences

- 码页转换仅限 Windows；非 Windows 平台其余码页仍回落 Latin-1
- 以下情形在 Windows 上同样回落 Latin-1：码页 0–3 是 Win32 的伪码页号（系统 ANSI / OEM / Mac / 线程码页），随系统而定，不交给系统转换；Win32 不认的码页；不支持 `MB_ERR_INVALID_CHARS` 的码页（本机实测 18 个——UTF-7、ISO-2022 系列、HZ、x-IA5 系列，带状态编码逐字符试转本就不成立）
- 逐字节的解码入口随双字节码页的支持移除：BIFF5 的 LABEL / STRING 跨 CONTINUE 路径与公式串字面量改为收齐字节后整段解码
- cp936 取 Windows 码表，与 xlrd 所用的 Python gbk 码表不是同一张：两千余个码位不同（主要是映射到私有区的码位与欧元符 0x80），常用字符一致；与 xlrd 对拍时只取双方一致的字符
- 系统头的引入集中在 `src/core/text.cpp` 顶部一处：`<windows.h>` 置于 `import std;` 之前，前置 `NOMINMAX` 与 `WIN32_LEAN_AND_MEAN` 两个头文件配置开关（无语言等价物）；平台差异收口在同一个条件编译块内——Windows 分支是 `MultiByteToWideChar` 与 `GetCPInfo` 的薄封装，其余平台是同名函数的空实现，主流程不随平台分叉。`MultiByteToWideChar` 来自 kernel32，属 CMake 给每个可执行文件默认链接的基础系统库，直接链接，不走运行时动态加载（那条约束针对的是非基础系统库）

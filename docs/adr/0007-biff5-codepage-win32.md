# BIFF5 码页：cp1252 保留码表，其余码页走 Windows 码页转换

BIFF5 的 8 位字符串按 CODEPAGE 记录解码。cp1252 继续用内置码表（确定性强、不依赖系统）；其余码页（cp936、cp1251 等）改用 Win32 `MultiByteToWideChar`，非法字节出一个 U+FFFD 且不吞掉后续字节。此前其余码页一律回落 Latin-1，中文、西里尔文文件乱码（已登记的遗留缺口，本决定销案）。

## Considered Options

- 维持只支持 cp1252：拒绝——中文等码页的文件是真实负载
- Boost.Nowide：不可用——没有码页接口
- Boost.Locale：需编译 boost_locale 与 ICU，违背零 Boost（ADR-0005）
- 非法字节直接报 `kParse`：拒绝——解码层对非法码元的一贯做法是替换，孤立代理项同样出 U+FFFD

## Consequences

- 码页转换仅限 Windows；非 Windows 平台其余码页仍回落 Latin-1

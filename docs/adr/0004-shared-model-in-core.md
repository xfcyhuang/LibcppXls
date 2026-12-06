# 共享数据模型归 core，OLE 容器独立成模块，引擎互不依赖

`Workbook` / `Worksheet` / `Cell` 等读侧共享数据模型从 `src/xls/reader.hpp` 迁到 `src/core`（命名空间 `cppxls::core`；前半已由 issue #29 落实——模型与四个访问器在 `src/core/model.{hpp,cpp}`，`xlsx/reader.hpp` 的转发别名删除，`Workbook` 以类型擦除的格式附件句柄 `std::unique_ptr<void, std::function<void(void*)>>` 持有 xlsx 引擎的格式附件，库内 `shared_ptr` 清零）；OLE2/CFB 容器的读写不是 BIFF 专有（xlsx 的加密包也用它），从 `src/xls` 独立为 `src/ole`；跨格式分流的 `cppxls::xls::parse_worksheet(wb, idx)` 删除，调用方按格式各自调用（后半——OLE 独立与分流入口删除——由 issue #30 落实）。这是 ADR-0001「按格式分治」的落实：此前两份文档都写数据模型在 core，实际它连同 xlsx 专属状态寄居在 xls 的头文件里，xls 引擎内含转调 xlsx 管线的分流，xlsx 再以别名引用 xls 的模型——两个引擎互相依赖。

## Considered Options

- 维持现状、只改文档：拒绝——分治只剩别名，任一引擎的改动都会波及另一格式
- OLE 容器并入 core：拒绝——core 是数据模型与共享工具，容器层是独立的格式能力
- 保留分流入口、让 xls 模块依赖 xlsx：拒绝——与「不建统一门面」冲突，也撞 GLOSSARY 回避词「单入口」

## Consequences

- 公共头路径变化；库无仓库外调用方，不留兼容层
- `Workbook` 以类型擦除的句柄持有格式附件（如 xlsx 引擎的 zip 中央目录），core 不依赖引擎

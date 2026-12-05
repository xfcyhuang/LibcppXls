# API 按格式分治，不建统一门面，删除 src/ro

> 数据模型的归属与引擎间依赖由 ADR-0004 落实。

xls 与 xlsx 的读、写四种入口各自独立暴露（`cppxls::xls::open_workbook_*` / `write_workbook_*` 与 `cppxls::xlsx::open_xlsx_*` / `write_workbook_*`），共享同一 `Workbook` 数据模型但命名空间分治；不新建跨格式的上层统一（读+写）门面——为此删除已建成的统一只读门面 `src/ro`（连同其测试与基准）。

## Considered Options

- 统一读写门面（calamine 式单入口）：拒绝——两格式管线各自完整（加密代际、流式能力、错误面不同），上层门面只能取交集语义
- ro 冻结保留（不再扩功能）：拒绝——留着就有人用，API 面与"分治"原则长期打架
- ro 标记 deprecated 渐退：拒绝——比直接删除多一轮包袱，无收益

## Consequences

- `CellValue` 类型化值、样式驱动日期识别、`iter_rows` 行级迭代随 ro 一并移除；流式消费由引擎级 `cppxls::xlsx::seq_*` 承担
- "不写统一门面"约束的是新的统一层；引擎内跨格式共享的 `src/core` / `src/formula` 不受影响

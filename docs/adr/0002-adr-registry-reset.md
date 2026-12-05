# ADR 登记处重置至 docs/adr/

> 被删理由的重新落档见 ADR-0005。

架构决策记录从 `ARCHITECTURE.md ## 七` 的表格迁移至 `docs/adr/` 顺序编号文件（`NNNN-slug.md`），编号从 0001 重新开始；旧表全部记录（原 ADR-001~046）**不迁移**，随迁移整节删除，README 与 code_review.md 中的旧编号引用一并清理——旧决策仅存于 git 历史。

## Considered Options

- 旧表 46 条按新编号逐条迁移：拒绝——重梳理成本高，且多数记录的内容已由 README/ARCHITECTURE 正文与 code_review.md 轮次记录承载
- 双轨（表 + 文件并存）：拒绝——两处登记必然分裂

## Consequences

- 旧编号 ADR-0xx 不再出现在活文档；考古走 git 历史
- 新决策一律落 `docs/adr/NNNN-slug.md`；格式与登记规则遵循 domain-modeling 惯例（极简、顺序号、必要时附 Considered Options / Consequences）

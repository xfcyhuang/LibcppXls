# 域文档

工程技能在探索本代码库时，应如何消费仓库的域文档。

## 动手探索之前，先读这些

- 仓库根目录的 **`GLOSSARY.md`**；或
- 根目录存在 **`GLOSSARY-MAP.md`** 时：它按上下文指向各自的 `GLOSSARY.md`，读与主题相关的每一份。
- **`docs/adr/`**：读与你即将工作的区域相关的 ADR。多上下文仓库里，还要检查 `src/<context>/docs/adr/` 中的上下文级决策。

这些文件若不存在，**静默继续**。不要提示缺失，也不要一上来就建议创建。`/domain-modeling` 技能（经 `/grill-with-docs` 与 `/improve-codebase-architecture` 触达）会在术语或决策真正落定时惰性创建它们。

## 文件结构

单上下文仓库（绝大多数仓库）：

```
/
├── GLOSSARY.md
├── docs/adr/
│   ├── 0001-event-sourced-orders.md
│   └── 0002-postgres-for-write-model.md
└── src/
```

多上下文仓库（以根目录存在 `GLOSSARY-MAP.md` 为标志）：

```
/
├── GLOSSARY-MAP.md
├── docs/adr/                          ← 系统级决策
└── src/
    ├── ordering/
    │   ├── GLOSSARY.md
    │   └── docs/adr/                  ← 上下文专属决策
    └── billing/
        ├── GLOSSARY.md
        └── docs/adr/
```

## 使用词汇表的术语

当你的输出提到某个域概念（issue 标题、重构提案、假设、测试名），使用 `GLOSSARY.md` 中定义的术语。不要漂移到词汇表明确回避的同义词。

若所需概念还不在词汇表里，这是一个信号：要么你在发明项目并不使用的语言（重新考虑措辞），要么存在真实缺口（记下来交给 `/domain-modeling`）。

## 标出 ADR 冲突

若你的输出与既有 ADR 矛盾，显式标出，而不是静默覆盖：

> _与 ADR-0007（event-sourced orders）矛盾，但值得重开，因为……_

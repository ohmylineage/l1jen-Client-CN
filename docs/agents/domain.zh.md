# 领域文档

工程类 skill 在探索代码库时应如何使用本仓库的领域文档。

## 探索前先读这些

- 仓库根目录的 **`GLOSSARY.md`**，或
- 根目录的 **`GLOSSARY-MAP.md`**（若存在）：它指向每个上下文各自的 `GLOSSARY.md`，把相关的都读一遍。
- **`docs/adr/`**：读与你要动的区域相关的 ADR。多上下文仓库里还要看 `src/<上下文>/docs/adr/` 里的上下文级决策。

这些文件若不存在，**静默继续**。不要指出它们缺失，也不要上来就建议创建。`/domain-modeling` skill（经 `/grill-with-docs` 和 `/improve-codebase-architecture` 触达）会在术语或决策真正确定时按需生成它们。

## 文件结构

单上下文仓库（多数仓库）：

```
/
├── GLOSSARY.md
├── docs/adr/
│   ├── 0001-event-sourced-orders.md
│   └── 0002-postgres-for-write-model.md
└── src/
```

多上下文仓库（根目录存在 `GLOSSARY-MAP.md`）：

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

## 使用术语表的词汇

当你的输出要命名一个领域概念（issue 标题、重构提案、假设、测试名）时，用 `GLOSSARY.md` 中定义的那个词。不要滑向术语表明确回避的同义词。

如果你需要的概念还不在术语表里，那是个信号：要么你在造项目并不使用的语言（重新考虑），要么确实有缺口（记下来交给 `/domain-modeling`）。

## 标出 ADR 冲突

如果你的输出与既有 ADR 相矛盾，明确指出来，而不是悄悄覆盖：

> _与 ADR-0007（事件溯源订单）冲突，但值得重新讨论，因为……_

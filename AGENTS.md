# AGENTS.md

## 语言

思考与回复一律使用中文，子代理也不例外：派发子代理时提示词用中文书写，并明确要求子代理用中文思考与汇报。

## Agent skills

### Issue tracker

Issue 跟踪在 GitHub Issues（github.com/xfcyhuang/LibcppXls），通过 `gh` CLI 操作。见 `docs/agents/issue-tracker.md`。

### Triage labels

默认 triage 标签词汇表：`needs-triage`、`needs-info`、`ready-for-agent`、`ready-for-human`、`wontfix`。见 `docs/agents/triage-labels.md`。

### Domain docs

单上下文布局：根目录一份 `GLOSSARY.md` + `docs/adr/`。见 `docs/agents/domain.md`。

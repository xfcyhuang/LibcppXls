# Issue 跟踪器：GitHub

本仓库的 issue 与规格（spec）以 GitHub issue 形式存在。所有操作使用 `gh` CLI。

## 约定

- **创建 issue**：`gh issue create --title "..." --body "..."`。多行正文用 heredoc。
- **读取 issue**：`gh issue view <number> --json number,title,body,labels,comments`。
- **列出 issue**：`gh issue list --state open --json number,title,body,labels,comments --jq '[.[] | {number, title, body, labels: [.labels[].name], comments: [.comments[].body]}]'`，配合适当的 `--label` 与 `--state` 过滤。
- **把 issue 设为父 issue 的子 issue**：`gh issue create --parent <parent> ...`，或事后 `gh issue edit <parent> --add-sub-issue <child>`（`gh` 2.94+）。旧版 `gh`：`gh api --method POST repos/<owner>/<repo>/issues/<parent>/sub_issues -F sub_issue_id=<child-db-id>`（数据库 id，见下方 **Blocking**）。无法使用子 issue 时，在子 issue 正文顶部写 `Part of #<parent>`。
- **Blocking**：用 GitHub **原生 issue 依赖**，这是规范的、UI 可见的表达。加依赖边：`gh issue create --blocked-by <n>,<n> ...` 或 `gh issue edit <child> --add-blocked-by <blocker>`（`gh` 2.94+）。旧版 `gh`：`gh api --method POST repos/<owner>/<repo>/issues/<child>/dependencies/blocked_by -F issue_id=<blocker-db-id>`，其中 `<blocker-db-id>` 是阻塞方的数字 **数据库 id**（`gh api repos/<owner>/<repo>/issues/<n> --jq .id`，不是 `#number`，也不是 node_id）。依赖功能不可用时，退回在子 issue 正文顶部写 `Blocked by: #<n>, #<n>` 一行。所有阻塞方都关闭后，票才算解除阻塞。
- **统计开放阻塞方**：`gh api repos/<owner>/<repo>/issues/<n> --jq .issue_dependencies_summary.blocked_by`（仅计开放阻塞方；0 表示可以开工）。`gh issue view <n> --json blockedBy` 会连已关闭的一并列出，需过滤：`--jq '[.blockedBy.nodes[] | select(.state == "OPEN")] | length'`。
- **评论**：`gh issue comment <number> --body "..."`
- **加 / 去标签**：`gh issue edit <number> --add-label "..."` / `--remove-label "..."`
- **关闭**：先用 `gh issue comment <number> --body "..."` 说明原因，再 `gh issue close <number>`。对已关闭的 issue，`gh issue close --comment` 会照常落下评论并以退出码 0 结束。

在克隆目录内运行时，`gh` 会自动从 `git remote -v` 推断仓库。

只允许把 issue 提交到用户自己的仓库。绝不提交到 `mattpocock/skills`（这些技能的来源仓库），除非用户拥有它。在 fork 中，`gh` 可能默认指向上游父仓库，因此会话内第一次 `gh issue create` 之前，先用 `gh repo view --json nameWithOwner` 核对目标；若不是用户自己的仓库，先向用户确认。

## Pull request 作为 triage 面

**PRs as a request surface: no.** _（若本仓库要把外部 PR 当作功能请求处理，改为 `yes`；`/triage` 读取此标志。）_

设为 `yes` 时，PR 与 issue 走相同的标签与状态，使用 `gh pr` 的等价命令：

- **读 PR**：`gh pr view <number>`，然后 `gh pr view <number> --comments`（非 TTY 下 `--comments` 只打印评论、不打印正文），以及 `gh pr diff <number>` 看 diff。
- **列出待 triage 的外部 PR**：`gh api --paginate 'repos/{owner}/{repo}/pulls?state=open' --jq '.[] | select(.author_association | IN("OWNER","MEMBER","COLLABORATOR") | not) | {number, title, author: .user.login, author_association, labels: [.labels[].name]}'`。
- **评论 / 标签 / 关闭**：`gh pr comment`、`gh pr edit --add-label` / `--remove-label`、`gh pr close`。

GitHub 的 issue 与 PR 共用一套编号空间，裸 `#42` 可能是任一者：先用 `gh pr view 42` 解析，失败再退回 `gh issue view 42`。

## 当技能说 "publish to the issue tracker"

创建一个 GitHub issue。

## 当技能说 "fetch the relevant ticket"

按上方 **读取 issue** 的方式读取。

## Wayfinding 操作

供 `/wayfinder` 使用。**地图（map）**是单个 issue，**子** issue 作为票据。

- **Map**：单个带 `wayfinder:map` 标签的 issue，正文承载 Notes / Decisions-so-far / Fog。`gh issue create --label wayfinder:map`。
- **子票**：作为 GitHub 子 issue 关联到 map（见 **把 issue 设为父 issue 的子 issue**）。子 issue 不可用时，把子票加进 map 正文的任务清单，并在子票正文顶部写 `Part of #<map>`。标签：`wayfinder:<type>`（`research` / `prototype` / `grilling` / `task`）。被认领后，把票 assign 给驱动的开发者。
- **Blocking**：见约定中的 **Blocking**。
- **Frontier 查询**：列出 map 的开放子票（`gh issue list --state open`，限定到 map 的子 issue / 任务清单），去掉有开放阻塞方（见 **统计开放阻塞方**，或 `Blocked by:` 行里仍是开放 issue 的）或已有 assignee 的；按 map 内顺序取第一个。
- **认领**：`gh issue edit <n> --add-assignee @me`，这是该会话的第一个写操作。
- **解决**：`gh issue comment <n> --body "<answer>"`，然后 `gh issue close <n>`，最后把上下文指针（gist + 链接）追加到 map 的 Decisions-so-far。

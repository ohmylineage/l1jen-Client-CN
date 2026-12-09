# Issue 跟踪：GitHub

本仓库的 issue 与 spec 都是 GitHub issue（`javiercorrea/lineage-cliente`，私有）。一切都用 `gh` 完成。

**凭据：** `gh` 当前活动账号可能不是 `javiercorrea`（见 AGENTS.md 第 5 节）。若 `gh` 报 "Could not resolve to a Repository"，用 `GH_TOKEN=$(gh auth token -u javiercorrea)` 跑命令。

## 约定

- **创建：** `gh issue create --title "..." --body "..."`（多行正文用 heredoc）。加上区域标签（`proto`、`render`、`ui`、`mundo`、`servidor`、`docs`）。
- **读取：** `gh issue view <n> --json number,title,body,labels,comments`。
- **列表：** `gh issue list --state open --json number,title,body,labels,comments --jq '[.[] | {number, title, body, labels: [.labels[].name], comments: [.comments[].body]}]'`，按需加 `--label` 与 `--state`。
- **子 issue：** `gh issue create --parent <父> ...` 或 `gh issue edit <父> --add-sub-issue <子>`（`gh` 2.94+）。旧版 `gh`：`gh api --method POST repos/<owner>/<repo>/issues/<父>/sub_issues -F sub_issue_id=<子的数据库 id>`。没有子 issue 时：正文开头写 `Part of #<父>`。
- **评论：** `gh issue comment <n> --body "..."`
- **标签：** `gh issue edit <n> --add-label "..."` / `--remove-label "..."`
- **关闭：** `gh issue close <n> --comment "..."`

## Pull request 作为 triage 输入

**PR 作为请求面：否。** _（若外部 PR 被视为请求就写 `yes`；`/triage` 读这一行。）_

写 `yes` 时，PR 走同一套标签，用等价的 `gh pr` 命令（`gh pr view <n> --comments`、`gh pr diff <n>`、`gh pr edit --add-label`、`gh pr close`）。issue 与 PR 共用编号：解析 `#42` 时先 `gh pr view 42`，失败再 `gh issue view 42`。

## 当 skill 说"发布到 issue tracker"

创建一条 GitHub issue。

## 当 skill 说"取出这张工单"

按 **读取** 那样读它。

## Wayfinding

由 `/wayfinder` 使用。**地图**是一条 issue，**工单**是其子 issue。

- **地图：** 带 `wayfinder:map` 标签的 issue（Notes / Decisions-so-far / Fog）。
- **子工单：** 地图的子 issue（或在地图的 task list 里带 `Part of #<地图>`）。标签 `wayfinder:<类型>`（`research`/`prototype`/`grilling`/`task`）。认领它时即分配。
- **阻塞：** 原生依赖：`gh api --method POST repos/<owner>/<repo>/issues/<子>/dependencies/blocked_by -F issue_id=<阻塞者的数据库 id>`（数据库 id：`gh api repos/<owner>/<repo>/issues/<n> --jq .id`）。没有依赖时：开头写 `Blocked by: #<n>, #<n>`。所有阻塞者关闭后即解阻塞。
- **边界：** 地图里打开的、无打开阻塞、未分配的子 issue；按地图顺序取第一个。
- **认领：** `gh issue edit <n> --add-assignee @me`，本次会话的第一次写操作。
- **解决：** `gh issue comment <n> --body "<答复>"`、`gh issue close <n>`，并往地图的 Decisions-so-far 加一条指针（摘要 + 链接）。

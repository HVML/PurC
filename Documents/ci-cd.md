# PurC CI/CD 指南

核对日期：2026-09-12。事实来源是根目录 [.gitlab-ci.yml](../.gitlab-ci.yml)，本文件不表示远程流水线已经通过，复用既有 AI 审查作业。

## 当前行为

| 项目 | 当前配置 |
| --- | --- |
| 入口 | merge request、push 与 web 流水线；已有开放 MR 的分支跳过 push 流水线，没有开放 MR 时 push 触发构建/测试 |
| 默认 Runner 标签 | `magic-runner` |
| AI 审核 Runner 标签 | `e530c-runner` |
| 阶段 | `ai-review` → `build` → `test` |
| 默认构建 | `build-ci`、`PORT=Linux`、`RelWithDebInfo` |
| AI 审查 | 所有 MR（含文档与技能变更）均运行，`allow_failure: true` |
| 构建 | MR 跳过；其他允许的流水线执行配置、构建和 `sudo -n /usr/bin/cmake --install` |
| 测试 | MR 跳过；进入构建目录执行 `SHOW_STDERR=1 ./run_all_tests.sh` |
| 工作区 | `GIT_CLEAN_FLAGS: none`，不能假定每次都是全新构建 |

因此 MR 流水线成功不代表 C/C++ 构建和测试已通过，AI 审查也不是强制质量门禁。构建作业具有系统安装副作用，不能作为普通本地验证脚本直接照搬。当前没有独立的发布/部署阶段，但已有安装步骤会改变 Runner 环境。

有开放 MR 时，push 流水线被跳过，MR 流水线只执行 ai-review；
没有开放 MR 时，push 执行 build/test。手动 web 流水线规则保持不变。
下游 xGUI 应在对应 PurC 提交的 build/test 完成后再构建；仅有 MR
审核成功不能证明依赖已更新。当前安装发生在 build 作业中、测试之前，
失败的测试不会回滚安装。共享标签不保证未来作业位于同一主机，需核对
Runner manager/system ID 与安装前缀；当前配置并非跨项目依赖门禁。

## 调查与报告

核对项目、提交 SHA、流水线来源、作业状态与实际测试数量；区分未触发、跳过、允许失败和通过。测试脚本零用例及共享日志限制见 [验证指南](development-and-validation.md)。本地检查不能替代对应提交的远程结果。

AI 审查代码内嵌在 `ci/claude_review/`，运行时仍依赖审核容器镜像和 CI 专用变量；不得提交仓库令牌、个人设备配置或环境锁文件。读取日志与制品时只提取必要诊断，令牌和原始敏感内容不进入报告。

## 后续改进方向

后续 CI 任务可按需求增加 MR 构建/测试、零测试失败检查、隔离安装前缀、每作业独立日志、依赖与镜像固定版本，以及 Darwin 验证。上述是尚未实施的方向，不属于当前 harness 的自动检查能力；实施时需要核对 Runner 环境和已有安装依赖。


## Fork 提交与合并路径

本项目固定使用 `origin`（fork：`lionel/purc`）作为源仓库，`upstream`（原始仓库：`hvml/purc`）的 `master` 作为 MR 目标。当前本地分支跟踪哪个 remote 不能替代该约定；不在 upstream 新建功能分支，不向当前跟踪分支默认提 MR。

1. 核对两个 remote 的地址、fork 关系、`upstream/master` 最新提交与工作区改动。若当前分支带有无关历史，在独立工作区从目标分支整理本次变更，避免夹带其他提交；保留用户原工作区。
2. 将选定改动创建为本地提交，推送到 `origin/<source-branch>`，使该本地任务分支跟踪 fork 分支。也可在明确采用 API 提交时写入 fork 项目，但不能把提交写到原始仓库来替代 fork。
3. 通过 GitLab API 在源 fork 项目创建 MR：`POST /projects/:fork_id/merge_requests`，填写 `source_branch`、`target_project_id=:upstream_id`、`target_branch=master` 和英文标题/描述。先查询是否已有同源同目标 MR，避免重复创建。创建后核对 `source_project_id` 为 fork、`target_project_id` 为 upstream、目标分支为 `master`、SHA 与源分支最新提交一致。
4. 后续修复继续提交到同一个 fork 源分支。AI 审核必须在 upstream 项目的最新 MR 提交上执行；fork 自己的流水线不能代替原始项目审核，按下节通过目标项目的 MR pipeline API 触发并核验。
5. 获得明确合并授权且满足项目合并条件后，通过目标项目 MR API 合入 upstream/master；以预期源 SHA 防止合入未审核的新提交。AI 审核通过不等于已合并。合并后按授权同步本地和 fork，先保留未提交工作，不强制重置用户分支。

MR 和流水线操作使用 API，不操作浏览器。读取根 `.env` 中 `GITLAB_URL`、`GITLAB_TOKEN`；若源、目标权限分离，可为 fork 请求单独配置 `GITLAB_FORK_TOKEN`。只解析所需键，不输出或提交秘密。令牌须分别具有创建源项目 MR和启动目标项目流水线所需权限；SSH 推送权限不能替代 API 权限。权限不足时保留已完成提交并明确报告，不改用 upstream 功能分支绕过 fork 流程。

## 创建或更新 MR 后自动审核

创建 MR 或更新其源码提交时，必须在原始目标项目运行根 `.gitlab-ci.yml` 的 `ai-review` 作业。只修改标题或正文而提交 SHA 未变时，复用已有审核结果。使用 GitLab API，不操作浏览器，不在本地直接执行 CI 中的 Docker、安装或部署脚本。

审核运行时代码保存在 `ci/claude_review/`。作业在传递模型和 GitLab 凭据前，必须将该目录的 Git tree ID 与 CI 配置中的 `CC_AI_REVIEW_TRUSTED_TREE` 白名单比较；不匹配时立即失败。维护者审核运行时代码后，使用 `git rev-parse HEAD:ci/claude_review` 得到新值，并在同一次受审变更中显式更新白名单。普通业务代码变更不会改变该 ID。

审核容器以只读方式挂载源码，且不接收 GitLab 发布令牌。容器只生成审核 JSON 和差异文件，退出后由 Runner 宿主使用项目内 `publish.py` 发布评论。模型工具权限不允许任意 `cat`，以缩小不可信 MR 内容发生提示注入时的凭据和文件写入面。

1. 从 MR API 核对 `target_project_id`、IID 和最新源码 SHA，以目标项目 ID 为准，不能仅凭远端名 `origin` 判断原始仓库。
2. 查询 `GET /projects/:id/merge_requests/:iid/pipelines`，检查目标项目中最新提交的 `merge_request_event` 流水线及其 `ai-review` 作业。已有等待、运行或成功的对应审核时复用，不重复触发。
3. 若没有对应审核，通过 `POST /projects/:id/merge_requests/:iid/pipelines` 创建 MR 流水线。不要改用普通分支 pipeline API：其事件类型不同，可能触发构建/安装而跳过 AI 审核。
4. 使用 `GET /projects/:id/pipelines/:pipeline_id/jobs` 核对 `ai-review` 的状态，记录项目、提交 SHA、流水线与作业链接。自动触发后完成这次状态核验；若仍排队或运行，明确报告，不能写成通过。
5. 失败、取消、跳过、缺少 Runner/变量或权限时报告具体阻塞，不无限重试。需要修复时先查必要的脱敏诊断；新提交后重新核对，不能复用旧 SHA 的审核。

当前配置保留 `allow_failure: true`，所以流水线成功不能代替 AI 审核作业成功；作业成功也不等于没有审核发现。查看审核结果时分别报告执行状态与发现。跨 fork 的 MR 在目标项目执行前核对来源分支和 CI 变更是否属于当前授权，不能把模板规则当作运行任意外部代码的授权。

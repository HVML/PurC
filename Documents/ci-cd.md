# PurC CI/CD 指南

核对日期：2026-11-20。事实来源为根目录 `.gitlab-ci.yml`、公共 AI Foundry 固定提交 `a92a6da370f5445871f41b039195bea11b01a699` 的模板及 GitLab API 读回结果。此处描述配置与权限，不代替某个提交的流水线结果。

## 流水线行为

| 项目 | 当前配置 |
| --- | --- |
| 入口 | merge request、push 与 web 流水线；已有开放 MR 的分支跳过 push 流水线 |
| 默认构建 Runner | `hvml-build-test` |
| AI Review Runner | `ai-review-host`，模板默认值；由在线 Group shell Runner 提供 |
| 阶段 | `ai-review` → `ai-review-gate` → `check` |
| AI Review | 通过固定 SHA `a92a6da370f5445871f41b039195bea11b01a699` 引入 `hvml/ai-foundry` 的模板，由 `AF_ENABLE_AI_REVIEW=true` 启用 |
| MR 构建与测试 | 跳过；MR 流水线执行模型审核和发布／门禁 |
| 普通 push 构建 | 原始项目 163 无开放 MR 时运行 `build-test:purc`，同一容器内构建、测试，成功后打包 SDK |
| 构建目录 | `build-ci-$CI_JOB_ID`、`PORT=Linux`、`RelWithDebInfo` |
| 构建工作区 | 构建作业使用 `GIT_STRATEGY: clone`、`GIT_CLEAN_FLAGS: -ffdx` 及作业专属构建目录，避免混入旧测试程序或包。 |

`build-test:purc` 位于 `check` 阶段，脚本按构建、非 root 测试、安装暂存、SDK 打包顺序执行，任何前置失败均阻止生成 SDK 包。审核门禁仍先于质量作业，MR 构建保持跳过。

公共审核作业的模板和实现固定在 `tools/ai-foundry` 子模块；`.gitlab-ci.yml` include ref 必须与子模块 gitlink 一致。项目通过 `.ai-foundry.json` 声明审核上下文、PurC 任务／验证技能和里程碑策略。根工作约定链接公共政策、MR 处理技能和 info Issue 治理技能。现有 `ci/claude_review/` 审核实现已退役，不要恢复第二套模型调用或评论发布流程。

构建与测试使用固定摘要的 `purc-buildenv` Docker 镜像（`sha256:37e218c03db5aed5be0848203fd20e591f1a95f0e73aa1aebaf5cf3ac5b506e0`）。恢复历史 `ci/build/validate-linux.sh` 和报告转换脚本 `ci/build/run-tests.py`，不恢复旧 AI 审核实现。测试以非 root 用户执行，覆盖权限拒绝行为；通过后才以 DESTDIR 暂存 SDK 安装树。

上传的 SDK 包为 `ci-output/packages/purc-linux-amd64-$CI_COMMIT_SHA.tar.gz`，只包含安装树（`usr/local` 下的安装文件），不包含构建目录、测试可执行程序或测试运行数据。保留原有 `SHA256SUMS`、`build-info.txt`、`toolchain-packages.txt`；构建日志、CMakeCache 和测试报告另随作业制品保留 30 天。打包后打印实际字节数，便于核对上传限制。不再生成 `purc-test-runtime.tar.gz`。这恢复了公共 `hvml-ci-infra` 的 `purc-sdk` 输入格式；发布仍须按该工程规则通过 Web/API 指定成功作业和摘要启动，并非本作业自动发布镜像。

## 容器构建参数

参数的版本化来源是 `ci/build/validate-linux.sh` 中的 CMake 配置命令；根目录 `.gitlab-ci.yml` 负责镜像、Runner 和作业入口，不是 Runner 宿主机配置或镜像内的默认 CMake 缓存。配置命令每次显式传入以下参数，恢复迁移前成功的 Docker 构建选项：

| 参数 | 值 | 用途 |
| --- | --- | --- |
| `PORT` | `Linux` | Linux 平台 |
| `CMAKE_BUILD_TYPE` | `RelWithDebInfo` | 优化构建并保留调试信息 |
| `ENABLE_API_TESTS` | `ON` | 编译 API 测试 |
| `ENABLE_DNSSD` | `OFF` | 镜像中的 Avahi 兼容接口不支持所需共享连接标志 |
| `ENABLE_EXTDVOBJ_MATH` / `FS` / `PY` / `SQLITE` | 均为 `ON` | 明确构建四类外部动态对象 |
| `CMAKE_INSTALL_PREFIX` | `/usr/local` | 容器安装前缀，构建时通过 DESTDIR 暂存 |
| `cmake --build --parallel` | `2` | 编译并发数，沿用原成功脚本的限制 |

镜像及系统依赖定义在公共工程 `hvml/hvml-ci-infra` 的 `images/purc-buildenv/Dockerfile`。实际 CMake 结果保存在容器工作目录的 `build-ci-$CI_JOB_ID/CMakeCache.txt`，配置后复制到 `ci-output/CMakeCache.txt`，随作业制品保留 30 天（编译失败也收集）。配置后核验测试、DNS-SD 和四个外部对象开关，防止旧缓存或选项失效改变验证范围。SDK 包只在测试通过后产生；不自动启动镜像发布。

## Foundry 运行配置

- `AF_ENABLE_AI_REVIEW=true` 已配置在上游项目 `hvml/purc`（项目 163），以便 MR 事件运行公共审核门禁。
- Group 24 提供模型地址、模型标识及审核令牌；Group `CC_AI_REVIEW_GITLAB_TOKEN` 为 masked。项目专用发布令牌也必须保持 masked。
- Group 未设置 `AF_RUNNER_TAG` 时，公共模板默认使用 `ai-review-host`。启用前应通过 API 核验至少一个具有此标签的 Runner 在线；当前 Runner 19、28 在线且具有该标签。
- `AF_CLAUDE_VERSION` 可选，不在消费项目安装或升级 Runner 工具。
- 凭据边界须按 GitLab 版本核验：GitLab CE 的 Group 变量只能使用 `*` 环境作用域，模型与发布审核作业都会收到 Group 凭据；`Masked` 只遮蔽日志，不能阻止 CI 作业读取变量。2026-10-10 的 GitLab API 元数据读回显示 Group 24 的四个变量作用域均为 `*`，模型与发布令牌虽为 masked，均未设为 protected；项目 163 的重复变量也未设为 protected。API 核验只读取变量名称与属性，未读取令牌值或验证令牌权限。GitLab 文档说明父项目运行 fork MR 流水线时 CI 变量会提供给流水线，而 fork MR 无法访问 protected 变量；因此不能把 masked 当作安全边界，也不能在未重新设计审核凭据传递前盲目把令牌改为 protected。只允许对可信任的 fork MR 在目标项目运行带凭据的流水线；运行前审阅 MR 的 CI 配置，未经信任的 fork 不得触发父项目流水线。发布令牌应使用专用自动化身份并仅授予所需 API 权限，具体配置见 [Foundry 集成指南](../tools/ai-foundry/docs/integration.md) 与 [GitLab CI/CD 变量保护说明](https://docs.gitlab.com/ci/variables/#protect-a-cicd-variable) 及 [fork MR 流水线说明](https://docs.gitlab.com/ci/pipelines/merge_request_pipelines/#run-pipelines-in-the-parent-project)。
- `ai-review-host` 必须运行在专用主机与专用操作系统账号下，不得与部署账号或生产配置共用。同一 UID 的并发作业可以读取彼此的文件与进程，Shell Runner 不构成 OS 沙箱。主机应预装 Git、Python 3.11+ 与 Claude CLI；从 4 并发开始，完成真实作业验收后再考虑提高到 8。GitLab API 可核验 Runner 在线状态和标签，但不能证明操作系统账号、生产凭据隔离或主机并发设置；这些部署属性需由 Runner 管理员核验。具体要求见 [Foundry 集成指南](../tools/ai-foundry/docs/integration.md) 与 [执行架构说明](../tools/ai-foundry/docs/architecture.md)。
- AI Foundry 项目为 internal。只有目标项目 163 的 MR 审核作业会检出 pinned submodule，因此需要项目 163 在 Foundry job-token allowlist 中；已通过 API 核验。构建作业仅允许原始项目 163 运行，并使用 `GIT_SUBMODULE_STRATEGY: none`；fork 255 不运行该构建作业。所有流水线解析 `include:project` 时，触发用户仍须具备 Foundry 项目读取权限。
- 上游项目必须启用 fork MR 流水线在父项目运行，并满足 GitLab 对 fork 所有者触发父项目流水线的权限要求；项目 163 的 `ci_allow_fork_pipelines_to_run_in_parent_project` 已通过 API 核验为 `true`。变更 fork 或项目设置后，重新读取该属性及精确 head 的流水线，确认流水线归属项目 163、来源为 `merge_request_event` 且事件类型为 `detached`；若流水线落在源 fork，不能把上游没有审核作业视为门禁通过。
- 审核实现要求 detached MR pipeline（`CI_MERGE_REQUEST_EVENT_TYPE=detached`）；合并结果流水线或 merge train 会使审核作业失败并阻断门禁。当前 MR 的已核验流水线为 detached；启用其他 MR 流水线类型前，须先确认公共模板支持该事件类型。
- AI Foundry 是 internal 子模块，普通本地构建和外部打包不需要它；无读取权限时应非递归克隆且不要初始化该子模块，例如 `git clone https://github.com/HVML/PurC.git`。有权限的维护者如需查看上述政策或运行接入检查，在仓库根执行 `git submodule update --init tools/ai-foundry`。当前仓库 CI 只有目标项目的 AI Review 作业递归检出 Foundry；原始项目 build-test 使用 `GIT_SUBMODULE_STRATEGY: none`，本仓库没有其它递归子模块的打包或镜像作业。其他 CI 项目如需检出该子模块，必须先授予 Foundry 读取权限并加入对应 job-token allowlist；不要把项目 163/255 的授权推定为对其他项目或账号有效。
- 源 fork `lionel/purc`（项目 255）的 MR 目标是 `hvml/purc`（项目 163）`master`。审核由目标项目承载的跨仓库 MR 流水线运行；fork 的普通 push 构建不能替代目标项目的 AI Review。

## 调查和审核核验

核对 MR 的目标项目、IID 和当前 head SHA，再通过 GitLab API 查询目标项目该 SHA 的 MR 流水线与所有 AI 作业。已有相同 SHA 的成功或运行中审核应复用。公共模板模型与发布作业均为阻断作业；需分别核验模型、发布／门禁状态及完整 findings。MR 阶段跳过 build/test，因此审核通过不代表解释器构建或测试已运行。

更新 Foundry 固定版本时，在同一次提交中同时更新 `tools/ai-foundry` gitlink 与 `.gitlab-ci.yml` include ref；先初始化子模块，再从仓库根运行 `python3 tools/ai-foundry/scripts/check-integration.py` 核验二者一致。该脚本需要完整 Git 元数据；CI 的 `--ci` 模式还会核对 `CI_COMMIT_SHA`。检查失败时按报错定位 pin、include 或工作区提交不一致后再提交。

创建或更新 MR 源提交后，应核验源分支位于个人 fork、push URL 与 fork 身份一致，并在目标项目复用／核验由该提交触发的 MR 流水线。使用 GitLab API，不操作浏览器，也不手动创建 build/test 流水线。读取本地根 `.env` 时仅解析所需键；该文件已由 `.gitignore` 忽略，仍不得暂存、提交或输出其中凭据。

新 MR 标题和描述为英文，使用 [MR 模板](../.gitlab/merge_request_templates/Default.md)，标题采用 Conventional Commits；讨论回复中文。普通模式按公共政策处理 findings 与剩余 info Issue；`AI Review: strict` 模式要求完整 findings 为空且不登记新 info。Markdown 审核意见同样按公共政策处置：`minor` 及以上会阻断门禁，须修复；`info` 按普通模式的剩余信息治理规则处理，不以“纯文档”为由绕过门禁。

## Fork 提交与合并路径

源分支只推送到个人 fork `lionel/purc`（项目 255），目标为原始仓库 `hvml/purc`（项目 163）的 `master`。先核验实际 push URL、源分支与目标仓库身份，再通过 GitLab API 从源 fork 项目创建跨项目 MR；绝不在原始仓库创建源分支。更新现有 MR 时保留其源／目标身份，不另建重复 MR。MR 标题和描述用英文，标题采用 Conventional Commits 并遵循 [模板](../.gitlab/merge_request_templates/Default.md)。

公共 AI Foundry 是 internal 项目。只有目标仓库 MR 流水线的 `ai-review-model` 与 `ai-review-publish` 作业会检出 pinned submodule（模板在作业级设置 `GIT_SUBMODULE_STRATEGY: normal` 和 `GIT_DEPTH: "0"`），所以只需将目标项目 163 列入 Foundry job-token allowlist。fork 255 不运行 build-test，不需要为此配置 Foundry job-token allowlist；不过 fork pipeline 解析 `include:project` 时，触发用户仍须有 Foundry 读取权限。只有目标项目 MR pipeline 运行审核门禁；fork push pipeline 不替代 AI Review。不得将提交或分支写入 `hvml/purc` 来绕过 fork 流程。

## 创建或更新 MR 后自动审核

审核由目标项目的 `merge_request_event` 自动启动。使用 GitLab API 按目标项目、MR IID 和精确 head SHA 读取流水线；优先复用该 SHA 已存在的流水线，不为同一 SHA 重试模型审核。检查 `ai-review-model` 与 `ai-review-publish` 作业、完整报告及 `.ci-reports/ai-review/` 制品；只有 MR 事件确实未创建流水线时，才可通过 API 创建 MR 流水线。禁止手动创建 build/test 流水线。MR 流水线按本文件的阶段规则跳过 PurC build/test；审核门禁通过不等于 C/C++ 已构建或测试。

版本名 `ver1.0.11` 来自公共上游的 Git 标签，而非 `VERSION` 文件。可用 `git -C tools/ai-foundry rev-parse 'ver1.0.11^{commit}'` 核对其提交为 `a92a6da370f5445871f41b039195bea11b01a699`；CI include 与子模块 gitlink 始终按此完整 SHA 校验。

当前固定版本的模型执行超时为 `CC_REVIEW_TIMEOUT_SECONDS=3600`（60 分钟），审核作业总超时为 70 分钟，预留清理及制品上传时间；并非取消超时限制。两项默认值由公共模板维护。

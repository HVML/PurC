# PurC 智能体工作约定

适用于整个仓库。先阅读 [AI-CONTEXT.md](AI-CONTEXT.md)，再按任务定位实现与测试；历史方案和本地生成的知识库不能替代当前代码。

## 工作方式

1. 确认目标与工作区已有变更，保留用户未提交的文件。按当前授权完成实现和必要验证，不机械地逐阶段请求批准。
2. 沿公共头文件、实现、调用方和测试定位问题。涉及构建时同时检查公共选项与目标平台配置。
3. 遵守 [编码约定](Documents/CODING_CONVENTION.md) 和 [工程规范](Documents/software-engineering.md)。按 [验证指南](Documents/development-and-validation.md) 选择检查，记录真实结果和未运行原因。
4. 不用重置工作区、覆盖已有构建目录或系统安装完成普通验证。安装、发布及外部操作遵守用户任务范围和环境权限。

## 项目边界

- 公共 C API、返回值、错误码、引用计数与资源所有权是兼容契约；修改时追踪所有调用方。私有结构不应随意暴露为公共接口。
- 区分 HVML 解析、VCM 表达式求值、VDOM、协程解释执行与文档/渲染器状态。解析成功不能证明运行语义正确。
- PurC 与渲染器分离。PURCMC 报文测试、无界面运行和真实目标渲染器分别提供证据，不可相互替代。
- 外部动态对象、fetcher、文件及网络操作可能产生真实副作用；测试使用临时数据和明确的服务环境。
- 生成文件应追踪生成器、模板与 CMake 规则；第三方代码保留上游来源与许可证，避免无关修改。
- Linux 与 Darwin 的依赖和功能开关不同；单平台构建不能代表其他平台已通过。
- 不把零测试、跳过、超时或环境缺失报告为通过；当前 CI 边界见 [CI/CD 指南](Documents/ci-cd.md)。
- 不提交凭据、运行日志、数据库或本机路径配置。审查删除行和历史版本时也不输出秘密值。

## 项目技能

按任务读取；是否自动发现取决于宿主配置，也可直接读取文件。

| 任务 | 技能 |
| --- | --- |
| 功能、修复、重构与 MR | [purc-task](.agents/skills/purc-task/SKILL.md) |
| 代码审查与回归分析 | [purc-code-review](.agents/skills/purc-code-review/SKILL.md) |
| 检查选择、执行与失败分析 | [purc-validation](.agents/skills/purc-validation/SKILL.md) |

## 公共 AI Review

- [AI Review 政策](tools/ai-foundry/policies/ai-review.md)
- [MR 评审处理](tools/ai-foundry/skills/engineering-mr-review/SKILL.md)
- [info Issue 治理](tools/ai-foundry/skills/ai-review-info-triage/SKILL.md)
- Markdown 审核意见同样按公共 AI Review 政策处置：`minor` 及以上会阻断门禁，须修复；`info` 按普通模式的剩余信息治理规则处理，不以“纯文档”为由绕过门禁。

## 文档与合并请求

新文档放在现有 `Documents/`，使用小写英文与连字符命名；`AGENTS.md`、`AI-CONTEXT.md`、`README.md`、`SKILL.md` 等约定文件名除外。

沿用参考工程的 MR 约定：标题和描述使用英文，标题使用 Conventional Commits 前缀（如 `fix(variant): ...`、`docs: ...`），功能增强用 `feat:`。使用 [MR 模板](.gitlab/merge_request_templates/Default.md)，保留真实换行、验证结果和重要限制。创建或更新后核对远端保存的标题与正文；无法核验时明确说明。日常沟通和仓库文档可以使用中文。

创建 MR 或更新源码提交后，必须按 [自动审核流程](Documents/ci-cd.md#创建或更新-mr-后自动审核) 通过 GitLab API 核验原始目标项目的 MR 流水线。MR 事件自动运行 `ai-review-model` 和 `ai-review-publish`；复用同 SHA 的已有流水线，并检查两个作业及 `.ci-reports/ai-review/` 完整制品。只有自动 MR 流水线确实缺失时才通过 API 创建 MR 流水线；不得手动创建 build/test 流水线。

MR 固定从 `origin`（`lionel/purc`）源分支提交到 `upstream`（`hvml/purc`）的 `master`。本地改动先提交并推送 fork，不在原始仓库创建功能分支。完整路径见 [Fork 提交流程](Documents/ci-cd.md#fork-提交与合并路径)。

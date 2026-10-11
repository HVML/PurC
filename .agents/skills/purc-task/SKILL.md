---
name: purc-task
description: 在 PurC 仓库实施功能、修复、重构或准备合并请求时使用。沿 C API、解释器、插件和平台构建定位变更，维护资源所有权与兼容契约。
---

# PurC 任务实施

先读 [工作约定](../../../AGENTS.md) 与 [项目上下文](../../../AI-CONTEXT.md)，按范围查阅 [工程规范](../../../Documents/software-engineering.md)。

## 定位和实施

1. 查看已有变更，确定输入、期望输出及失败语义。保留用户的构建目录、本地脚本和未提交工作。
2. 沿公共/私有头文件、实现、调用方和 `Source/test` 定位。解析、表达式求值、协程执行和渲染状态分别检查，避免只修复表面输出。
3. 对 C API 和 variant 修改，明确引用、借用、转移、销毁与错误返回；检查失败路径及容器持有关系。新增接口同步头文件、实现与调用测试。
4. 对 HVML 行为修改，用最小输入覆盖正常执行和对应错误路径；对 PURCMC/fetcher 修改，检查报文与连接生命周期及实际消费者。
5. 新增或生成源码时追踪生成器、输入、`Sources.txt` 和平台 CMake 列表。平台条件或可选插件修改核对启用与禁用时的构建依赖。

## 验证与交付

按 [验证指南](../../../Documents/development-and-validation.md) 选择有意义的检查。涉及运行依赖时可读取 [验证技能](../purc-validation/SKILL.md)。实际编译、用例运行与目标渲染器集成分别报告，不把零测试或环境缺失当作通过。

交付说明最终行为、兼容影响、实际结果及未覆盖范围。重大接口或架构决策更新相关文档；普通修复保持范围集中。

## MR

使用 [英文模板](../../../.gitlab/merge_request_templates/Default.md)。标题采用 `type: English summary` 或 `type(scope): English summary`；功能增强用 `feat`，修复用 `fix`，文档用 `docs`，其余按 `refactor`、`test`、`ci`、`build`、`chore` 选择。描述使用英文 Markdown 与真实换行，保留验证和重要限制。范围变化后同步修改标题与正文，创建/更新后核对远端保存结果。提交、推送与发布是否执行取决于当前用户授权。

创建 MR 或更新源码后，按 [自动审核流程](../../../Documents/ci-cd.md#创建或更新-mr-后自动审核) 核对目标项目和最新 SHA。MR 事件自动运行 `ai-review-model` 与 `ai-review-publish`；优先复用同 SHA 流水线，检查两个作业及 `.ci-reports/ai-review/` 完整制品。只有自动 MR 流水线确实缺失时才通过 GitLab API 创建 MR 流水线；不得手动创建 build/test 流水线，也不得用普通 push 流水线代替 AI Review。

本项目使用 fork 流程：本地提交推送到 `origin`（`lionel/purc`），通过源 fork 的 MR API 创建指向 `upstream`（`hvml/purc`）`master` 的 MR，再在目标项目运行审核。遵守 [Fork 提交流程](../../../Documents/ci-cd.md#fork-提交与合并路径)，不要按当前分支的 tracking remote 推断 MR 目标，也不要写入 upstream 功能分支。

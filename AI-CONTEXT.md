# PurC 项目上下文

核对日期：2026-11-12。本文提供当前代码导航与工程边界，不表示功能已经在本机或 CI 验收。工作约定见 [AGENTS.md](AGENTS.md)。

## 定位与构建

PurC 是 C/C++ 实现的 HVML 解释器，同时提供可嵌入的 C 库与命令行程序；界面渲染通过独立渲染器协作完成。使用说明与样例见 [中文 README](README-zh.md) 和 [英文 README](README.md)。

根 [CMakeLists.txt](CMakeLists.txt) 当前声明项目版本 1.0.0、API 版本 1.0，最低 CMake 3.15；必须选择 `PORT`。公共配置使用 C99、C++17，C 代码还使用部分 C11 能力，参见 [编码约定](Documents/CODING_CONVENTION.md)。Linux、Darwin 的具体依赖以 `Source/cmake/OptionsLinux.cmake`、`OptionsDarwin.cmake` 为准；存在 Windows 选项不代表原生 Windows 已验证。

## 系统地图

以下完整路径相对于仓库根目录；同一单元格内的简写路径沿用前一项的 `Source/PurC/` 前缀。

| 入口 | 职责与定位方向 |
| --- | --- |
| `Source/PurC/include/`、`include/private/` | 公共 C API 与私有契约；先核对所有权、错误语义及可见性 |
| `Source/PurC/variant/`、`dvobjs/` | 动态类型、容器、序列化及内置动态对象 |
| `Source/PurC/hvml/`、`ejson/`、`vcm/`、`vdom/` | HVML/EJSON 解析、表达式求值与虚拟文档 |
| `Source/PurC/interpreter/`、`instance/`、`executors/` | 解释执行、实例、协程及执行器 |
| `Source/PurC/document/`、`dom/`、`html/` | 文档抽象、DOM 与 HTML 处理 |
| `Source/PurC/pcrdr/`、`include/purc-pcrdr.h` | 渲染器连接和消息契约 |
| `Source/PurC/fetchers/`、`Source/RemoteFetcher/` | 数据获取与独立远程 fetcher 组件 |
| `Source/ExtDVObjs/` | 可选外部动态对象及其平台依赖 |
| `Source/CSSEng/`、`Source/DOMRuler/` | CSS 与布局相关组件 |
| `Source/Executables/`、`Source/Samples/` | 命令行程序与 HVML 样例 |
| `Source/CodeTools/`、`Source/PurC/Scripts/` | 代码生成与构建辅助工具 |
| `Source/cmake/`、各模块 `CMakeLists.txt`、`Platform*.cmake` | 功能开关、源码清单、平台依赖和安装规则 |
| `Source/test/`、`Source/valgrind/` | 模块测试、运行脚本与内存检查配置 |
| `Source/WTF/`、`Source/ThirdParty/` | 基础设施与第三方依赖，修改前核对来源 |

## 关键契约

- `purc_variant_t` 等对象的创建、引用、借用、转移与销毁应沿实际 API 检查；容器插入、回调及失败分支尤其容易改变生命周期。
- 公共 API 兼容性包括符号、结构布局、枚举/错误值和行为语义。头文件与实现必须一起审查，不能只以本仓库编译通过证明下游兼容。
- CSSEng 的旧 filter 单值接口已由有序结构化列表取代，迁移和所有权约定见 `Documents/css-filter-api-migration.md`；该变更对应共享库 SOVERSION 1。
- 解析、求值和执行分层验证；变更 HVML 元素或表达式时覆盖成功、错误和异常处理路径，并核对相关样例。
- PURCMC 的编码、长度、请求/响应关联、句柄与连接生命周期需要真实协议证据。mindstudio 等消费者拥有自己的运行层；不要将其应用编排规则移入解释器。
- 文件、网络、外部动态对象及执行器的能力取决于编译开关和运行环境。PurC 执行不应被视为完整文件系统或网络沙箱。
- 更改生成结果时同时维护源模板/生成逻辑，核对公共源码列表及平台列表，防止只在已有构建缓存中生效。

## 验证与现状

`ENABLE_API_TESTS` 控制 `Source/test`，默认值在 `Source/cmake/PurCFeatures.cmake` 中为 ON；配置时优先查找系统 GTest，找不到时使用仓库内 GTest。测试按模块组织，部分使用 `GTEST_DISCOVER_TESTS`；不能假定根目录 CTest 已递归发现所有用例。

`Source/test/run_all_tests.sh` 被复制到构建根目录，按可执行文件发现测试并设置插件路径。它使用共享日志 `/var/tmp/purc-tests.log`，未发现测试或查找失败时返回非零；运行条件及命令见 [开发与验证指南](Documents/development-and-validation.md)。

GitLab CI 使用固定 SHA 的 HVML AI Foundry 模板审核 MR；MR 构建和测试仍跳过，审核门禁先于质量作业。普通构建包含系统安装，不能直接当作无副作用的本地验证入口。详见 [CI/CD 指南](Documents/ci-cd.md)。已有开放 MR 的分支跳过 push 流水线，没有开放 MR 时 push 触发构建/测试流水线。创建或更新 MR 后按 CI/CD 指南核验目标项目中最新提交的模型审核和发布门禁。

阅读优先级：当前用户目标与工作约定 → 实现及测试 → 当前维护文档 → 历史设计与生成知识。发现冲突应明确记录并按任务修正，不能将历史报告当成当前验证结果。

## 仓库协作路径

`origin` 为 fork `lionel/purc`，`upstream` 为原始项目 `hvml/purc`。任务提交进入 fork 源分支，MR 目标固定为 upstream/master；AI 审查运行在原始项目的 MR 流水线中。工作区未提交文件不会参与远程审核，须先形成远程提交。

## PurC 1.0.0 MR !25 审核边界

以下仅适用于尚未关闭或合并的 MR !25，不是项目长期工程规范；该 MR 结束后本节失效，不适用于后续 MR 或日常开发。

本轮只审核 1.0.0 发布涉及的源代码、公共头文件及核心文档，重点是版本/API/ABI、相关调用方和发布说明的一致性。审核引发的修改不得改变对外接口函数的签名、ABI 或可观察行为（包括公开版本宏与内联函数的返回值）；需要改变这些契约的意见只记录风险，留待单独的兼容性决策。编译、安装、运行脚本及构建配置不在本轮审核或修改范围内，包括 CMake 文件、`Source/Tools/debian/**`、跨平台安装和字体安装脚本；不通过非变更行意见或文档中的构建、安装、运行步骤重新提出这些问题。已有超出本轮范围的意见应记录范围结论，不改写原始报告或调整问题级别。

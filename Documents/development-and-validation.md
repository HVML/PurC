# PurC 开发与验证指南

核对日期：2026-09-12。以下命令从仓库根目录开始，除非明确切换目录。它们是执行入口，不是本机通过报告。

## 配置与构建

基础环境包括 CMake 3.15+、C/C++ 编译器、Python 3、Bison 3.0+、Flex 2.6.4+、GLib 与 zlib；Linux 配置还要求 PNG 和 Threads。完整依赖及可选组件以 [Linux 配置](../Source/cmake/OptionsLinux.cmake)、[Darwin 配置](../Source/cmake/OptionsDarwin.cmake) 和 [README](../README.md) 为准。Python 解释器与外部 PY 对象的开发库要求不同，不把解释器存在视为开发库齐备。

使用未占用的独立构建目录。Linux 示例：

```sh
cmake -S . -B build-harness -DPORT=Linux -DCMAKE_BUILD_TYPE=Debug -DENABLE_API_TESTS=ON
cmake --build build-harness --parallel 4
```

macOS 将 `PORT` 改为 `Darwin`。确认实际探测到的 Bison/Flex 版本和依赖路径；不要将他人的 Homebrew/MacPorts/Python 绝对路径复制为项目默认值。更换平台、编译器或重要开关时使用新目录，避免覆盖已有 `build/`。普通验证不需要 `sudo cmake --install`。

`Source/cmake/OptionsCommon.cmake` 设置 C99 与 C++17。配置结果和 `CMakeCache.txt` 用来确认实际功能开关；记录与任务相关的 `ENABLE_*` 值，不只记录配置命令。

## 针对性测试

先读目标模块的 `Source/test/<module>/CMakeLists.txt` 和测试代码，确认目标名称、夹具、服务和文件副作用。例如只验证 variant：

```sh
cmake --build build-harness --target test_variant --parallel 4
cd build-harness
export PURC_EXECUTOR_PATH="$PWD/lib"
export PURC_DVOBJS_PATH="$PWD/lib"
export PURC_FETCHER_EXEC_PATH="$PWD/bin"
./Source/test/variant/test_variant --gtest_list_tests
./Source/test/variant/test_variant
```

从列出的名称中选择 `--gtest_filter`；报告实际运行的用例数量，确认过滤器没有匹配到零用例。插件测试需要先构建对应插件，编译单个测试目标不一定生成全部运行依赖。

需要 CTest 时，先在模块构建目录运行 `ctest -N` 核对发现数量，再执行相应测试；不要以根构建目录中“未发现测试”的成功退出码作为证据。测试工作目录与运行时路径应按目标测试确认。

## 聚合运行与限制

在已构建完成的构建根目录执行现有脚本：

```sh
cd build-harness
SHOW_STDERR=1 ./run_all_tests.sh
```

也可将 `Source/test/variant` 作为脚本第一个参数以缩小范围。实现见 [run_all_tests.sh](../Source/test/run_all_tests.sh)。执行前注意：

- 脚本通过 `find` 搜索可执行的 `test_*` 文件，零测试仍可能返回 0；必须检查汇总数量和预期目标是否存在。
- 即使 `SHOW_STDERR=1`，脚本也会尝试清空 `/var/tmp/purc-tests.log`。受限环境需遵守目录写入权限；共享机器不要并发运行该脚本覆盖其他测试日志。
- 脚本依赖 `truncate`，macOS 默认工具环境可能缺失；此时优先使用上面的测试程序入口，不能忽略脚本错误后声称聚合测试通过。
- `USE_VALGRIND=1` 依赖 Valgrind 及脚本中 Linux GLib suppression 路径。使用前核对环境；需要内存检查时根据平台选择可用的 Valgrind 或 sanitizer 配置并记录实际结果。
- fetcher、外部对象和渲染器用例可能需要额外进程、socket、数据库或网络。先读测试，使用临时数据；不使用真实用户数据完成验证。

## 证据与失败分类

| 层次 | 可以证明 | 不能替代 |
| --- | --- | --- |
| 文档检查 | 链接、声明与源码一致 | 编译或运行 |
| 配置与编译 | 当前平台/开关下可构建 | API 行为与内存安全 |
| 模块测试 | 实际运行的断言 | 未运行的插件/平台/集成行为 |
| HVML 执行 | 具体输入的解释器行为 | 目标渲染器的视觉及交互结果 |
| 真实渲染器集成 | 指定环境的协议和交互 | 其他渲染器及平台兼容性 |

记录命令、工作目录、平台、构建类型、相关开关、测试数量与结果。失败区分本次回归、已有问题、依赖缺失、超时、跳过或不支持；没有足够证据时保留不确定性。纯 harness 文档变更检查链接、技能 frontmatter 和变更差异即可，无需重建解释器。

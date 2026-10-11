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

聚合脚本保留调用者的 TZ；PY/SQLite 测试在执行固定时间戳期望前自行设置 UTC 并在结束后恢复，因此直接运行、聚合脚本和 CTest 都不依赖调用者时区。新增时区环境回归需要 UTC 与 Asia/Shanghai 的 zoneinfo 数据；缺失时以明确的测试断言失败，防止聚合脚本将跳过计为成功。权限相关测试应使用非 root 用户；系统时区替换的回归测试只操作临时目录。

在已构建完成的构建根目录执行现有脚本：

```sh
cd build-harness
SHOW_STDERR=1 ./run_all_tests.sh
```

也可将 `Source/test/variant` 作为脚本第一个参数以缩小范围。实现见 [run_all_tests.sh](../Source/test/run_all_tests.sh)。执行前注意：

- 脚本通过 `find` 搜索可执行的 `test_*` 文件，未发现测试或查找失败时返回非零；必须检查汇总数量和预期目标是否存在。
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

## 时区接口与回归范围

`$SYS.timezone()` / `$SYS.timezone!()` 的名称契约为平台 zoneinfo 目录中的名称，例如 `UTC`、`Asia/Shanghai`。这不是 libc `TZ` 完整语法的透传接口：POSIX 偏移/DST 规则串及任意绝对文件路径不在原有 setter 支持范围内，本轮不扩展该契约。getter 可识别名称前的冒号；空值按 UTC 处理并验证数据存在，无法映射为已知名称时返回 BAD_SYSTEM_CALL（静默调用为 false），避免返回不准确的 posixrules。普通 setter 仅修改进程环境，global 通过暂存链接和原子替换更新系统文件。

`$DATETIME.localtime()` 使用 libc 的进程时区语义；返回对象的 `tz` 优先保存可识别的 zoneinfo 名称；无法推导名称时保留原始 `TZ`（包括 POSIX 规则、绝对 zonefile 路径及空串）。`fmtbdtime` 与 `mktime` 把对象的 `tz` 作为 libc TZ 表达式使用，不套用 SYS 的名称校验；表达式的解释及无效表达式的回退遵循宿主 libc。显式时区参数仍要求 zoneinfo 名称。 未设置 TZ 且无法推导名称时，DATETIME 对象使用系统 zonefile 的绝对路径继续按本地时区转换，不要求该文件为符号链接；SYS 无法推断名称时仍返回明确错误，不把未知时区冒充为 UTC。临时转换后恢复调用前的环境，包括原来未设置 TZ 的情况。`datetime_timezone_environment` 验证保存对象后切换进程时区仍能正确往返，并覆盖环境恢复。

MR !20 的本地修复验证在 macOS arm64 上执行：Darwin Debug 的 `test_dvobjs_system --gtest_filter=dvobjs.timezone*` 实际运行 3 个 GTest；Darwin RelWithDebInfo（FS/PY/SQLITE=ON）的 `test_extdvobjs_py`、`test_extdvobjs_sqlite` 各运行 2 个 GTest，FS 的 `dvobjs_fs_tempname` 运行 1 个。均通过；PY/SQLite 还以外部 `TZ=Asia/Shanghai` 验证测试内隔离。对应提交和最新结果见 MR 描述。此证据不代替 Linux 或全量测试，MR 构建跳过不算通过。

DATETIME 后续修复在同一 Darwin Debug 构建中运行完整 `test_dvobjs_datetime`，5 项通过；SYS 时区 3 项通过。`time_prt` 曾因测试期望在恢复 TZ 后格式化而产生错误时区后缀（纽约时间误配 +0000）。使用真实基线 `49f1c178f47ead4fa94b8787389040b8d153c7da` 的 datetime 实现与测试源码在相同构建中复现失败后，修正测试期望的格式化时机，并对该场景使用固定夏令时时间戳。该对比仅替换两份 DATETIME 源码，不代表完整基线构建。

并发边界：DATETIME 的临时时区转换沿用进程级 `TZ`/`tzset()`，SYS 的环境写入和宿主 libc 调用也共享该状态。本轮不承诺多线程无锁安全；多线程宿主须在调用方串行化时区转换及环境访问，不能在其他线程同时读取/修改 TZ。仅给 DATETIME 加局部锁不能保护 SYS、插件和宿主直接访问，因此本轮明确约束而不引入不完整的锁保证。

系统时区测试已删除访问真实 `/etc/localtime` 的 global setter 用例；所有替换验证均在临时目录进行。后续边界测试还覆盖未设置 TZ 的 DATETIME 往返和合法时间戳 -1，相关 8 项 GTest 重新通过；使用 setter 共用的内部事务函数及临时目标路径覆盖提交成功、文件提交失败时旧 TZ 恢复及未设置状态恢复，无生产路径注入开关。

DATETIME 的 `year` 为从 1900 起算的整数偏移，本实现保留 1900 年的两端余量（`INT_MIN + 1900` 至 `INT_MAX - 1900`）；超界、非有限数和非整数在调用 libc 前拒绝。bdtime 的 `tz` 允许 libc 表达式，长度上限为 PATH_MAX，拒绝控制字符与等号；空串仍表示 libc 的 UTC 选择。该轻量校验与 SYS 共用，但仅 SYS 额外要求 zoneinfo 名称，不能据此拒绝 DATETIME 的合法绝对路径和 POSIX 规则。这不是访问控制接口，受限宿主须在调用边界施加自身的文件访问策略。

自动验证覆盖实际共用事务及临时文件，不调用生产 global setter 指向的系统路径。公共错误码映射由生产 setter 共用的内部函数测试，非 root 下还在只读临时目录验证权限失败与环境回滚；global 关键字到固定系统路径的传递在此轮静态审查；真实系统路径与平台权限的端到端验收仍需在可恢复的专用环境人工验证，不能把内部事务测试宣称为这部分实机验收。

原子替换的暂存目录与目标必须位于同一文件系统。异常终止可能留下 `<目标>.XXXXXX` 目录；正常路径会清理，清理失败通过 PurC 日志报告。不要按名字通配自动清扫：同前缀目录也可能属于并发执行中的事务。管理员应在确认无活动事务、核对目录所有者及内容后再清理残留。文件提交和环境恢复同时失败时，返回首个提交错误，日志同时记录恢复错误；本轮未用故障注入模拟内存耗尽造成的恢复失败。

SYS timezone setter 的第二参数为 `local`/`global` 字符串；为兼容既有静默调用，非法选项在静默模式下降级为 local，并清除该选项产生的错误，非静默模式仍失败。测试同时断言成功/失败值及错误码。

DATETIME 显式命名时区参数接受单个冒号前缀（例如 `:Asia/Shanghai`），去掉前缀后仍执行 zoneinfo 名称校验；bdtime 在无法推导 zoneinfo 名称时保存的原始 libc 表达式不变。格式化后端失败统一经过 getter 的静默返回路径；mktime 复用校验/归一化时已经计算的时间戳，避免二次切换 TZ。

本轮 CMake 重新生成后，Darwin WTF 目标缺少构建根下 cmakeconfig.h 的搜索路径。本地验证通过为构建命令设置 `CPATH=<现有构建目录的绝对路径>` 完成，未覆盖 CMakeCache；随后完整 DATETIME 5 项与 SYS 时区 3 项通过（包括预期失败格式化、冒号参数与权限回滚）。此环境补充不作为 Linux 构建证据。

数值时间参数在转换为 time_t 前统一检查有限性和实际类型范围，使用排他的 2 次幂上界避免 INT64_MAX 浮点舍入越界；负小数规范化为向下取整的秒与非负微秒。空格式串单独返回 INVALID_VALUE。回归覆盖极大数值、负小数往返、非法TZ字符/超长值和名称优先回传。

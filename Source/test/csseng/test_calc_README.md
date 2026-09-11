# CSS Calc() 功能测试用例

本目录包含 CSS calc() 功能的完整测试用例，覆盖以下方面：

## 测试文件列表

### 1. test_calc_parse.c - 解析器单元测试
**测试范围**:
- 基本 calc() 解析
- min()/max()/clamp() 解析
- var() 在 calc() 中
- 嵌套表达式
- 运算符优先级
- 单位处理
- 错误情况

**运行**:
```bash
./test_calc_parse
```

### 2. test_calc_evaluate.c - 求值器单元测试
**测试范围**:
- 基本值求值
- 单位转换 (vw, vh, em, rem 等)
- 百分比解析
- min/max/clamp 求值
- 带单位处理的运算符求值

**运行**:
```bash
./test_calc_evaluate
```

### 3. test_calc_tree_ops.c - 表达式树操作测试
**测试范围**:
- 树深度复制
- 树相等性比较
- 树销毁
- 内存管理
- NULL 处理

**运行**:
```bash
./test_calc_tree_ops
```

### 4. test_calc_cascade.c - 级联和合成测试
**测试范围**:
- calc 树从解析样式到计算样式的转移
- 合成期间的 calc 树转移（继承）
- 一个样式表中的多个 calc 表达式
- calc 表达式在级联中的持久性

**运行**:
```bash
./test_calc_cascade
```

### 5. test_calc_integration.c - 集成测试
**测试范围**:
- 完整的 CSS 解析到计算样式
- 真实世界的 calc() 使用场景
- 响应式布局模式
- 复杂 calc() 表达式

**运行**:
```bash
./test_calc_integration
```

### 6. test_calc_performance.c - 性能测试
**测试范围**:
- 解析性能
- 求值性能
- 树复制性能
- 内存使用

**运行**:
```bash
./test_calc_performance
```

## 构建说明

测试用例已添加到 `CMakeLists.txt` 中，构建项目后会自动生成测试可执行文件。

```bash
cd build
make test_calc_parse
make test_calc_evaluate
make test_calc_tree_ops
make test_calc_cascade
make test_calc_integration
make test_calc_performance
```

## 测试覆盖矩阵

| 测试文件 | 解析 | 求值 | 树操作 | 级联 | 合成 | 集成 | 性能 |
|---------|------|------|--------|------|------|------|------|
| test_calc_parse | ✅ | | | | | | |
| test_calc_evaluate | | ✅ | | | | | |
| test_calc_tree_ops | | | ✅ | | | | |
| test_calc_cascade | | | | ✅ | ✅ | | |
| test_calc_integration | ✅ | | | | | ✅ | |
| test_calc_performance | ✅ | ✅ | ✅ | | | | ✅ |

## 对应的 calc_impl.md 测试建议

根据 `calc_impl.md` 第 8.4 节的测试建议：

### 单元测试
- ✅ calc 解析器测试 → test_calc_parse.c
- ✅ calc 求值器测试 → test_calc_evaluate.c
- ✅ calc 树复制测试 → test_calc_tree_ops.c
- ✅ calc 树相等性测试 → test_calc_tree_ops.c
- ✅ 级联转移测试 → test_calc_cascade.c
- ✅ 合成转移测试 → test_calc_cascade.c

### 集成测试
- ✅ CSS 解析集成测试 → test_calc_integration.c
- ✅ 样式选择集成测试 → test_calc_cascade.c
- ✅ 渲染求值集成测试 → test_calc_evaluate.c

### 性能测试
- ✅ calc 表达式求值性能 → test_calc_performance.c
- ✅ calc 树复制开销 → test_calc_performance.c
- ✅ 内存占用测试 → test_calc_performance.c

## 预期输出

所有测试通过后，每个测试文件会输出类似：
```
Starting calc() parsing tests...

PASS: test_calc_addition - parsed calc(100px + 50%)
PASS: test_calc_subtraction - parsed calc(100% - 20px)
...

All calc() parsing tests passed!
```

性能测试会输出时间统计：
```
Starting calc() performance tests...
Note: Times are in milliseconds, lower is better

PERF: parse_simple_calc: 15.234 ms total, 0.001523 ms/iter, 656438.45 iter/sec
...

All performance tests completed!
```

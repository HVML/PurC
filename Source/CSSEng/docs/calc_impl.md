# CSS Calc() 功能实现分析文档

**文档版本**: 1.0  
**分析日期**: 2026-06-19  
**分析对象**: `calc.diff`

---

## 目录

1. [概述](#1-概述)
2. [数据结构变化](#2-数据结构变化)
3. [CSS 解析流程变化](#3-css-解析流程变化)
4. [CSS 计算样式生成流程](#4-css-计算样式生成流程)
5. [CSS 自动生成代码流程](#5-css-自动生成代码流程)
6. [CSS Calc 计算流程](#6-css-calc-计算流程)
7. [关键设计决策](#7-关键设计决策)
8. [影响范围统计](#8-影响范围统计)

---

## 1. 概述

### 1.1 改动目标

本次改动将 CSS 引擎中的 `calc()` 表达式处理从**占位符实现**改造为**完整的表达式树解析与求值系统**，支持以下功能：

- ✅ `calc()` 函数
- ✅ `min()` 函数
- ✅ `max()` 函数
- ✅ `clamp()` 函数
- ✅ `var()` CSS 变量引用
- ✅ 响应式单位支持（vw, vh, vmin, vmax 等）

### 1.2 核心改动

| 改动类型 | 改动前 | 改动后 |
|---------|-------|-------|
| 解析方式 | 创建占位符节点 | 递归下降解析器构建完整 AST |
| 存储方式 | 无特殊存储 | 并行数组存储表达式树 |
| 求值时机 | 无法求值 | 运行时动态求值 |
| 级联处理 | 无 calc 感知 | 自动检测并转移 calc 树 |
| 支持函数 | 仅 calc() | calc/min/max/clamp/var |

---

## 2. 数据结构变化

### 2.1 新增单位类型

**文件**: `Source/CSSEng/bytecode/bytecode.h`

```cpp
typedef enum unit {
    UNIT_PX    = 0,
    UNIT_EM    = 1,
    // ... 其他单位
    UNIT_FR    = 21,
    
    UNIT_CALC  = 22,  // ← 新增
    
    UNIT_PCT   = (1 << 8),
    // ...
} unit;
```

**作用**: 标识该值为 calc 表达式索引，而非普通维度值。

---

### 2.2 新增 CSS 单位枚举

**文件**: `Source/CSSEng/include/csseng-types.h`

```cpp
typedef enum css_unit {
    CSS_UNIT_PX                 = 0x00,
    // ... 其他单位
    CSS_UNIT_FR                 = 0x20,
    CSS_UNIT_CALC               = 0x21,  /* calc() / min() / max() / clamp() */
} css_unit;
```

---

### 2.3 扩展 calc 上下文

**文件**: `Source/CSSEng/include/csseng-types.h`

**改动前**:
```cpp
typedef struct css_calc_context {
    int32_t font_size;
    int32_t root_font_size;
    int32_t line_height;
} css_calc_context;
```

**改动后**:
```cpp
typedef struct css_calc_context {
    int32_t font_size;
    int32_t root_font_size;
    int32_t line_height;
    
    // ← 新增响应式单位支持
    int32_t cblock_width;    /* 包含块宽度（px） */
    int32_t cblock_height;   /* 包含块高度（px） */
    int32_t viewport_width;  /* vw 单位（px） */
    int32_t viewport_height; /* vh 单位（px） */
    float   density;         /* DPI 缩放因子 */
} css_calc_context;
```

**作用**: 支持所有响应式单位的运行时求值。

---

### 2.4 新增公共 API

**文件**: `Source/CSSEng/include/csseng-types.h`

```cpp
/* 求值表达式树 */
css_error css__calc_evaluate(css_calc_node *expr,
        css_calc_context *context, int32_t *result, uint32_t *unit);

/* 销毁表达式树 */
css_error css__calc_destroy(css_calc_node *expr);

/* 深度复制表达式树 */
css_calc_node *css__calc_deep_copy(css_calc_node *expr);

/* 表达式树相等性比较 */
bool css__calc_is_equal(css_calc_node *a, css_calc_node *b);
```

---

### 2.5 样式存储扩展

**文件**: `Source/CSSEng/select/stylesheet.h`

```cpp
typedef struct css_style {
    uint32_t *bytecode;          /* 原有 bytecode */
    uint32_t used;               /* 已使用条目数 */
    uint32_t allocated;          /* 已分配条目数 */
    struct css_stylesheet *sheet;
    
    /* ← 新增：calc 表达式树存储 */
    css_calc_node **calc_trees;      /* 表达式树数组 */
    uint32_t calc_tree_count;        /* 已存储数量 */
    uint32_t calc_tree_alloc;        /* 分配容量 */
} css_style;
```

**存储策略**:
- 解析时将 calc 树存入 `calc_trees[]`
- 返回数组索引（转为 `css_fixed`）作为引用
- 避免在 bytecode 中直接存储复杂树结构

---

### 2.6 计算样式扩展

**文件**: `Source/CSSEng/select/computed.c`

```cpp
css_computed_style {
    /* ... 原有字段 ... */
    
    /* ← 新增：按属性 ID 索引的 calc 树 */
    css_calc_node **calc_expressions;
    uint32_t calc_expression_count;
}
```

**新增 API**:
```cpp
css_calc_node *css_computed_style_get_calc(
        const css_computed_style *style, uint32_t prop_id);
```

---

### 2.7 表达式树节点类型

**文件**: `Source/CSSEng/include/csseng-types.h`

```cpp
typedef enum css_calc_node_type {
    CSS_CALC_NODE_NUMBER,      /* 无单位数字 */
    CSS_CALC_NODE_DIMENSION,   /* 带单位值 (px, em, rem 等) */
    CSS_CALC_NODE_PERCENTAGE,  /* 百分比 */
    CSS_CALC_NODE_OPERATOR,    /* 运算符 (+, -, *, /) */
    CSS_CALC_NODE_FUNCTION,    /* 嵌套函数 (min/max/clamp) */
    CSS_CALC_NODE_VAR,         /* CSS 变量引用 (var(--x, fallback)) */
} css_calc_node_type;
```

---

## 3. CSS 解析流程变化

### 3.1 总体解析流程

```
CSS 源码
    ↓
Tokenizer (词法分析)
    ↓
Parser (语法分析)
    ↓
Property Parser (属性解析器)
    ↓
css__parse_unit_specifier()
    ├─ 检测 FUNCTION 令牌
    │   └─> css__parse_calc_function()
    │        └─> parse_function_call()
    │             └─> 递归下降解析
    │                  └─> 构建表达式树
    │
    └─ 传统维度解析
```

---

### 3.2 calc 解析集成点

**文件**: `Source/CSSEng/parse/properties/utils.c`

**改动**:
```cpp
css_error css__parse_unit_specifier(css_language *c,
        const parserutils_vector *vector, int *ctx,
        uint32_t default_unit,
        css_fixed *length, uint32_t *unit,
        css_style *result)  // ← 新增参数
{
    consumeWhitespace(vector, ctx);
    
    // ← 新增：检测 calc() / min() / max() / clamp() 函数
    token = parserutils_vector_peek(vector, *ctx);
    if (token->type == CSS_TOKEN_FUNCTION && result != NULL) {
        css_calc_node *calc_expr = NULL;
        error = css__parse_calc_function(c, vector, ctx, &calc_expr);
        if (error == CSS_OK && calc_expr != NULL) {
            /* 存储 calc 表达式树到 style */
            *length = css__stylesheet_style_store_calc(result, calc_expr);
            *unit = CSS_UNIT_CALC;
            return CSS_OK;
        }
        *ctx = orig_ctx;
        return CSS_INVALID;
    }
    
    // ... 原有维度解析逻辑
}
```

**关键变化**:
1. 新增 `result` 参数，用于传递 `css_style*`
2. 检测到 FUNCTION 令牌时，调用 calc 解析器
3. 将表达式树存入 `style->calc_trees[]`
4. 返回索引作为 `length`，`unit = CSS_UNIT_CALC`

---

### 3.3 递归下降解析器

**文件**: `Source/CSSEng/parse/properties/calc.c`

**语法定义**:
```
expression = term (('+' | '-') term)*
term       = factor (('*' | '/') factor)*
factor     = NUMBER | DIMENSION | PERCENTAGE | '(' expression ')' | func
func       = calc() | min() | max() | clamp() | var()
```

**调用链**:
```
css__parse_calc_function()
    └─> parse_function_call()
         ├─> 解析函数名 (calc/min/max/clamp/var)
         ├─> 解析参数列表
         │    └─> parse_expression()
         │         └─> parse_term()
         │              └─> parse_factor()
         │
         └─> 构建表达式树 (css_calc_node)
```

**节点构建示例**:
```cpp
// 解析加法：calc(100px + 50%)
parse_expression()
    ├─ parse_term() → 100px (DIMENSION 节点)
    ├─ 检测到 '+'
    └─ parse_term() → 50% (PERCENTAGE 节点)
         ↓
    创建 OPERATOR 节点
    ├─ left  = DIMENSION(100px)
    ├─ op    = '+'
    └─ right = PERCENTAGE(50%)
```

---

### 3.4 属性解析器更新

**影响文件**: 约 50+ 个 `Source/CSSEng/parse/properties/*.c` 文件

**改动模式**:
```cpp
// 改动前
error = css__parse_unit_specifier(c, vector, ctx, 
                                   UNIT_PX, &length, &unit);

// 改动后
error = css__parse_unit_specifier(c, vector, ctx, 
                                   UNIT_PX, &length, &unit, result);
```

**允许 calc 的场景**:
- 传递 `result` 指针（非 NULL）
- 例如：`width`, `height`, `margin`, `padding` 等

**禁止 calc 的场景**:
- 传递 `NULL`
- 例如：`background_position`, `box_shadow` 等复杂属性

---

### 3.5 自动生成器更新

**文件**: `Source/CodeTools/parser/css_property_parser_gen.c`

**改动**:
```c
// 自动更新所有生成的属性解析器
error = css__parse_unit_specifier(c, vector, ctx, %s, &length, &unit, result);
```

**作用**: 确保新生成的属性解析器自动支持 calc 检测。

---

## 4. CSS 计算样式生成流程

### 4.1 样式选择流程

```
解析样式 (css_style)
    ↓
级联 (Cascade)
    ├─ css__cascade_length()
    │    └─ 检测到 CSS_UNIT_CALC
    │         └─ css__cascade_transfer_calc()
    │              └─ 从 parsed style 提取 calc 树
    │                   └─ 深度复制
    │                        └─ 存入 computed style->calc_expressions[prop_id]
    │
    └─ 设置普通值
         └─ set_width() 等
    ↓
计算样式 (css_computed_style)
```

---

### 4.2 级联转移机制

**文件**: `Source/CSSEng/select/properties/helpers.c`

**级联函数包装**:
```cpp
css_error css__cascade_length(uint32_t opv, css_style *style,
        css_select_state *state,
        css_error (*fun)(css_computed_style *, uint8_t, css_fixed, css_unit))
{
    css_error err = fun(state->computed, value, length, unit);
    
    // ← 新增：检测 calc 并转移
    if (err == CSS_OK && unit == CSS_UNIT_CALC) {
        css__cascade_transfer_calc(style, state, opv, length);
    }
    return err;
}
```

**转移函数实现**:
```cpp
static void css__cascade_transfer_calc(css_style *style,
        css_select_state *state, uint32_t opv, css_fixed calc_index_fixed)
{
    uint32_t calc_index = (uint32_t)calc_index_fixed;
    opcode_t prop_id = getOpcode(opv);
    
    // 从 parsed style 获取原始 calc 树
    css_calc_node *original = style->calc_trees[calc_index];
    
    // 深度复制（避免所有权冲突）
    css_calc_node *copy = css__calc_deep_copy(original);
    
    // 分配到 computed style
    if (state->computed->calc_expressions == NULL) {
        state->computed->calc_expressions = calloc(
            CSS_N_PROPERTIES, sizeof(css_calc_node*));
        state->computed->calc_expression_count = CSS_N_PROPERTIES;
    }
    
    state->computed->calc_expressions[prop_id] = copy;
}
```

---

### 4.3 合成转移机制

**文件**: `Source/CSSEng/select/properties/helpers.c`

**用途**: 在父子计算样式之间传递 calc 树（继承场景）

```cpp
void css__compose_calc_transfer(const css_computed_style *source,
        css_computed_style *result, opcode_t prop_id)
{
    css_calc_node *src_tree = source->calc_expressions[prop_id];
    
    // 深度复制
    css_calc_node *copy = css__calc_deep_copy(src_tree);
    
    // 分配到 result
    if (result->calc_expressions == NULL) {
        result->calc_expressions = calloc(
            CSS_N_PROPERTIES, sizeof(css_calc_node*));
        result->calc_expression_count = CSS_N_PROPERTIES;
    }
    
    result->calc_expressions[prop_id] = copy;
}
```

---

### 4.4 相等性比较

**文件**: `Source/CSSEng/select/arena.c`

**改动**:
```cpp
bool css__arena_style_is_equal(css_computed_style *a, css_computed_style *b)
{
    // ... 原有比较 ...
    
    // ← 新增：calc 表达式比较
    if (a->calc_expression_count != b->calc_expression_count) {
        return false;
    }
    if (a->calc_expressions != NULL && b->calc_expressions == NULL) {
        return false;
    }
    if (a->calc_expressions == NULL && b->calc_expressions != NULL) {
        return false;
    }
    if (a->calc_expressions != NULL) {
        for (uint32_t i = 0; i < a->calc_expression_count; i++) {
            if (!css__calc_is_equal(a->calc_expressions[i], 
                                    b->calc_expressions[i])) {
                return false;
            }
        }
    }
    
    return true;
}
```

---

## 5. CSS 自动生成代码流程

### 5.1 代码生成器架构

**文件**: `Source/CodeTools/select/select_generator.py`

**生成的文件**:
1. `autogenerated_computed.h` - computed style 结构体定义
2. `autogenerated_propset.h` - setter 函数声明
3. `autogenerated_propget.h` - getter 函数实现
4. `autogenerated_foo.c` - 占位文件

---

### 5.2 computed.h 生成

**改动**:
```python
class CSSGroup:
    def make_computed_h(self):
        t.append('typedef struct css_computed_style {')
        # ... 原有字段 ...
        
        # ← 手动添加 calc 字段标记
        t.append('/* css_calc_node **calc_expressions; -- Manual */')
        t.append('/* uint32_t calc_expression_count; -- Manual */')
        t.append('}')
```

**说明**: calc 字段需要手动添加，不由生成器自动管理。

---

### 5.3 配置排序优化

**文件**: `Source/CodeTools/select/select_config.py`

**改动**: 所有属性定义按字母序重新排列

**作用**:
- 提高可维护性
- 避免遗漏属性
- 便于代码审查

**新增属性**:
```python
('_foil_candidate_marks', 2, 'string'),
('_foil_color_danger', 2, 'color'),
('_foil_color_info', 2, 'color'),
('_foil_color_primary', 2, 'color'),
('_foil_color_secondary', 2, 'color'),
('_foil_color_success', 2, 'color'),
('_foil_color_warning', 2, 'color'),
```

---

### 5.4 CMakeLists.txt 集成

**文件**: `Source/CSSEng/CMakeLists.txt`

**改动**:
```cmake
# 移除 calc.c 的硬编码
list(REMOVE_ITEM CSSEng_SOURCES
    "parse/properties/animation.c"
    "parse/properties/box_shadow.c"
-   "parse/properties/calc.c"  # ← 移除
    "parse/properties/color.c"
    ...
)

# 自动生成器输出
add_custom_command(
    OUTPUT ... "autogenerated_foo.c"
    COMMAND ${CMAKE_COMMAND} -E touch "autogenerated_foo.c"
    list(APPEND CSSEng_SOURCES "autogenerated_foo.c")
)
```

**说明**: `calc.c` 不再从 `REMOVE_ITEM` 列表中排除，作为独立文件编译。

---

## 6. CSS Calc 计算流程

### 6.1 运行时求值流程

```
渲染阶段
    ↓
获取 computed style
    ↓
css_computed_style_get_calc(style, prop_id)
    └─> 返回 calc 表达式树
         ↓
css__calc_evaluate(expr, context, &result, &unit)
    ├─ 递归求值表达式树
    ├─ 解析百分比/相对单位
    │    ├─ vw → viewport_width
    │    ├─ vh → viewport_height
    │    ├─ em → font_size
    │    ├─ rem → root_font_size
    │    └─ % → cblock_width/height
    │
    └─ 返回最终像素值
```

---

### 6.2 求值器实现

**文件**: `Source/CSSEng/parse/language.h`

**核心逻辑**:
```cpp
css_error css__calc_evaluate(css_calc_node *expr,
        css_calc_context *context, int32_t *result, uint32_t *unit)
{
    switch (expr->type) {
    case CSS_CALC_NODE_NUMBER:
        *result = expr->data.number;
        *unit = CSS_UNIT_PX;  /* 无单位数字视为 px */
        return CSS_OK;
        
    case CSS_CALC_NODE_DIMENSION:
        *result = expr->data.dimension.value;
        *unit = expr->data.dimension.unit;
        return CSS_OK;
        
    case CSS_CALC_NODE_PERCENTAGE:
        *result = expr->data.percentage;
        *unit = CSS_UNIT_PCT;  /* 保留百分比，由上下文解析 */
        return CSS_OK;
        
    case CSS_CALC_NODE_VAR:
        /* var() 应在 compose 阶段解析 */
        if (expr->data.var.fallback != NULL) {
            return css__calc_evaluate(
                (css_calc_node *)expr->data.var.fallback,
                context, result, unit);
        }
        return CSS_INVALID;
        
    case CSS_CALC_NODE_OPERATOR:
        /* 递归求值左右子树 */
        error = css__calc_evaluate(left, context, &left_val, &left_unit);
        error = css__calc_evaluate(right, context, &right_val, &right_unit);
        
        /* 应用运算符，处理单位 */
        switch (expr->data.op.op) {
        case '+':
            /* 单位必须匹配或一方为 unitless */
            if (left_unit == right_unit || 
                left_unit == CSS_UNIT_PX || 
                right_unit == CSS_UNIT_PX) {
                *result = left_val + right_val;
                *unit = (left_unit != CSS_UNIT_PX) ? left_unit : right_unit;
            }
            break;
        case '*':
            /* 一方必须为 unitless */
            if (left_unit == CSS_UNIT_PX) {
                *result = (int64_t)left_val * right_val / FIXED_1;
                *unit = right_unit;
            } else if (right_unit == CSS_UNIT_PX) {
                *result = (int64_t)left_val * right_val / FIXED_1;
                *unit = left_unit;
            }
            break;
        case '/':
            /* 除数必须为 unitless 或单位相同 */
            if (right_unit == CSS_UNIT_PX) {
                *result = (int64_t)left_val * FIXED_1 / right_val;
                *unit = left_unit;
            } else if (left_unit == right_unit) {
                *result = (int64_t)left_val * FIXED_1 / right_val;
                *unit = CSS_UNIT_PX;  /* 结果无单位 */
            }
            break;
        }
        break;
        
    case CSS_CALC_NODE_FUNCTION:
        /* min/max/clamp 多参数求值 */
        for (uint32_t i = 0; i < nargs; i++) {
            css__calc_evaluate(args[i], context, &values[i], &units[i]);
        }
        
        switch (func_type) {
        case CSS_CALC_FUNC_MIN:
            /* 返回最小值 */
            break;
        case CSS_CALC_FUNC_MAX:
            /* 返回最大值 */
            break;
        case CSS_CALC_FUNC_CLAMP:
            /* clamp(min, val, max) → 限制在范围内 */
            break;
        }
        break;
        
    default:
        return CSS_INVALID;
    }
}
```

---

### 6.3 单位转换规则

| 运算符 | 左单位 | 右单位 | 结果单位 | 说明 |
|-------|-------|-------|---------|------|
| `+` / `-` | 相同 | 相同 | 相同 | 标准算术 |
| `+` / `-` | px | 任意 | 任意 | px 视为 unitless |
| `*` | px | 任意 | 右单位 | 左操作数 unitless |
| `*` | 任意 | px | 左单位 | 右操作数 unitless |
| `/` | 任意 | px | 左单位 | 除数 unitless |
| `/` | 相同 | 相同 | px | 结果为单位less 比率 |

---

### 6.4 响应式单位支持

**上下文映射**:
```cpp
css_calc_context {
    int32_t cblock_width;    /* 包含块宽度 → 用于 % */
    int32_t cblock_height;   /* 包含块高度 → 用于 % */
    int32_t viewport_width;  /* vw → 视口宽度 */
    int32_t viewport_height; /* vh → 视口高度 */
    float   density;         /* DPI 缩放 */
}
```

**单位解析**:
```cpp
parse_token_dimension() {
    // 识别单位字符串
    if (unit_len == 2 && p[0] == 'v' && p[1] == 'w') 
        *unit = CSS_UNIT_VW;
    else if (unit_len == 2 && p[0] == 'v' && p[1] == 'h') 
        *unit = CSS_UNIT_VH;
    else if (unit_len == 4 && p[0] == 'v' && p[1] == 'm' && p[2] == 'i' && p[3] == 'n') 
        *unit = CSS_UNIT_VMIN;
    else if (unit_len == 4 && p[0] == 'v' && p[1] == 'm' && p[2] == 'a' && p[3] == 'x') 
        *unit = CSS_UNIT_VMAX;
    // ... em, rem, ex, ch 等
}
```

---

## 7. 关键设计决策

### 7.1 表达式树持久化

**决策**: 不在解析时求值，而是保留完整 AST

**理由**:
- ✅ 支持运行时动态求值（响应式布局）
- ✅ 避免多次解析相同表达式
- ✅ 支持继承和级联时的树复制

**代价**:
- ⚠️ 需要额外的内存存储
- ⚠️ 需要管理树的生命周期（创建/复制/销毁）

---

### 7.2 零拷贝存储策略

**决策**: 使用索引引用避免在 bytecode 中存储复杂结构

**实现**:
```cpp
// 解析阶段
*length = css__stylesheet_style_store_calc(result, calc_expr);
*unit = CSS_UNIT_CALC;

// 级联阶段
uint32_t calc_index = (uint32_t)length;
css_calc_node *original = style->calc_trees[calc_index];
```

**优势**:
- ✅ bytecode 保持紧凑
- ✅ 避免序列化/反序列化开销
- ✅ 简化内存管理

---

### 7.3 深度复制隔离

**决策**: 级联/合成时复制树，避免所有权冲突

**理由**:
- ✅ parsed style 可能被多个 computed style 共享
- ✅ 避免悬空指针
- ✅ 支持独立的样式销毁

**实现**:
```cpp
css_calc_node *css__calc_deep_copy(css_calc_node *expr)
{
    css_calc_node *dst = calloc(1, sizeof(css_calc_node));
    dst->type = expr->type;
    
    // 递归复制子节点
    switch (expr->type) {
    case CSS_CALC_NODE_OPERATOR:
        dst->data.op.left = calc_node_deep_copy(expr->data.op.left);
        dst->data.op.right = calc_node_deep_copy(expr->data.op.right);
        break;
    case CSS_CALC_NODE_FUNCTION:
        for (uint32_t i = 0; i < expr->data.function.nargs; i++) {
            dst->data.function.args[i] = calc_node_deep_copy(
                expr->data.function.args[i]);
        }
        break;
    // ...
    }
    
    return dst;
}
```

---

### 7.4 向后兼容

**决策**: 保留 `css__parse_calc_function_legacy()` wrapper

**理由**:
- ✅ 兼容旧代码
- ✅ 渐进式迁移
- ✅ 降低集成风险

**实现**:
```cpp
css_error css__parse_calc_function_legacy(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result)
{
    css_calc_node *expr = NULL;
    css_error error = css__parse_calc_function(c, vector, ctx, &expr);
    if (expr != NULL) {
        css__calc_destroy(expr);  // 立即销毁，不存储
    }
    return error;
}
```

---

## 8. 影响范围统计

### 8.1 修改文件统计

| 类别 | 文件数 | 说明 |
|-----|-------|------|
| **核心解析器** | 1 | `calc.c` (完全重写，+590 行) |
| **类型定义** | 2 | `csseng-types.h`, `bytecode.h` |
| **解析工具** | 2 | `utils.c/h` |
| **样式存储** | 2 | `stylesheet.c/h` |
| **级联系统** | 3 | `helpers.c/h`, `computed.c`, `arena.c` |
| **代码生成器** | 2 | `select_generator.py`, `select_config.py` |
| **属性解析器** | ~50 | 所有 length 类型属性文件 |
| **自动生成器** | 1 | `css_property_parser_gen.c` |
| **构建系统** | 1 | `CMakeLists.txt` |
| **合计** | **~65** | |

---

### 8.2 代码量统计

| 改动类型 | 行数 | 说明 |
|---------|-----|------|
| **新增代码** | ~1200 行 | calc.c 解析器 + 求值器 |
| **修改代码** | ~600 行 | helpers.c, stylesheet.c 等 |
| **配置调整** | ~200 行 | select_config.py 排序 |
| **生成器改动** | ~400 行删除 | 移除 cascade.c 生成逻辑 |
| **属性解析器** | ~50 处 | 添加 result 参数 |

---

### 8.3 API 变化

**新增公共 API**:
```cpp
css_calc_node *css_computed_style_get_calc(...);
css_error css__calc_evaluate(...);
css_error css__calc_destroy(...);
css_calc_node *css__calc_deep_copy(...);
bool css__calc_is_equal(...);
css_fixed css__stylesheet_style_store_calc(...);
void css__compose_calc_transfer(...);
```

**修改 API**:
```cpp
// utils.h
css_error css__parse_unit_specifier(..., css_style *result);  // ← 新增参数

// properties.h
css_error css__parse_calc_function(..., css_calc_node **expr_out);  // ← 返回树
css_error css__parse_calc_function_legacy(..., css_style *result);  // ← 向后兼容
```

---

### 8.4 测试建议

**单元测试**:
1. ✅ calc 解析器测试（各种表达式）
2. ✅ calc 求值器测试（单位转换）
3. ✅ calc 树复制测试
4. ✅ calc 树相等性测试
5. ✅ 级联转移测试
6. ✅ 合成转移测试

**集成测试**:
1. ✅ CSS 解析集成测试
2. ✅ 样式选择集成测试
3. ✅ 渲染求值集成测试
4. ✅ 响应式单位测试

**性能测试**:
1. ✅ calc 表达式求值性能
2. ✅ calc 树复制开销
3. ✅ 内存占用测试

---

## 9. xGUI 调用链集成验证中发现的问题与修复方案（待评审）

**状态**: 🟡 待评审 —— 本章记录在补充"xGUI 完整调用链集成测试"
（`Source/test/csseng/test_calc_xgui_flow.c`）时发现的三个缺陷。其中两个
已实施并验证通过，第三个（架构性问题）仅给出方案，**待评审确认后再改代码**。

### 9.1 验证目标

集成测试复刻 xGUI/foil 在布局期消费 calc 的真实调用链：

```
css_select_style → css_computed_style_compose
  → css_computed_width()  返回 CSS_UNIT_CALC
  → css_computed_style_get_calc(style, length)  取回表达式树
  → css__calc_evaluate(expr, &ctx, ...)        求值
```

对应 xGUI 消费点：
[rdrbox-layout.c](file:///Users/gaolaihong/work/xgui/source/lib/foil/rdrbox-layout.c#L115)
中 `unit == CSS_UNIT_CALC` 分支。该契约要求 `css_computed_width()` 必须能
**原样返回 `CSS_UNIT_CALC (0x21)`**，并据 `length` 取回正确的 calc 树。

### 9.2 缺陷一：computed 样式 unit 字段位宽不足（已修复 ✅）

**现象**: `css_computed_width()` 返回的 `unit = 2 (CSS_UNIT_EM)`，而非
`CSS_UNIT_CALC`。

**根因**: 生成器把 `length` 类属性的 unit 字段宽度硬编码为 **5 bit**
（见 `Source/CodeTools/select/select_config.py`，`'unit', 'css_unit', 5`），
最大只能表示 `0x1F`。而单位枚举已扩展到
`CSS_UNIT_FR = 0x20`、`CSS_UNIT_CALC = 0x21`（见 `csseng-types.h`），写入时
被截断（`0x21 & 0x1F = 0x01`，叠加 type 位后读回为 2）。生成的 `set_width`
注释 `7bits: uuuuutt` 即 5 bit unit + 2 bit type。

**修复**: 将 unit 字段位宽 `5 → 6`。生成器 `make_bits_array()` 会据此自动
重排所有 length 属性的 shift/mask/index，无需手工改生成代码；CMake 已将
`select_config.py` 列为 `DEPENDS`，重建即重生成。

**验证**: 修复后 `unit = 33 (0x21)`，契约满足。

> 说明：本项仅改生成器的**配置输入**（`select_config.py`），未改生成器算法
> （`select_generator.py`），也未手工编辑 `build/DerivedSources` 下的产物。

### 9.3 缺陷二：compose 不搬运 calc 表达式树（已修复 ✅）

**现象**: 位宽修复后 `unit = CSS_UNIT_CALC` 正确，但
`css_computed_style_get_calc()` 返回 `NULL`。

**根因**: `css_computed_style_compose()` 逐属性调用 `compose` 回调，这些回调
只搬运 type/length/unit **位域**，不会搬运并行数组 `calc_expressions[]` 里的
表达式树。xGUI 先 select 再 compose，composed 样式因而丢失了 calc 树。
（既有的 `css__compose_calc_transfer()` 工具函数从未被调用。）

**修复**: 在 `css_computed_style_compose()` 的属性循环结束后，统一遍历
`prop_id`，按"child 优先、回退 parent"把源样式的 `calc_expressions[i]`
深拷贝进 composed 样式（见 `select/computed.c`）。

### 9.4 缺陷三：merge 阶段 calc 索引冲突（架构性问题，待评审 🟡）

**现象**: 单属性规则（如仅 `width: calc(...)`）工作正常；但当**同一规则含
多个 calc 属性**时，后续属性取回的是**错误的 calc 树**。例如：

```css
div {
  width:  calc(100% - 20px);
  height: calc(50vh - 10px);
  margin-left: calc(2 * 16px);
}
```

`height` 取回并求值得到的却是 `width` 的表达式（PCT/80）。

**证据**（临时插桩 `css__cascade_transfer_calc` 打印）:

```
[DIAG-XFER] prop_id=96 calc_index=0 tree=0x...   (width)
[DIAG-XFER] prop_id=41 calc_index=0 tree=0x...   (height)
[DIAG-XFER] prop_id=51 calc_index=0 tree=0x...   (margin-left)
```

三个属性的 `calc_index` **全为 0**，且 cascade 阶段都从
`style->calc_trees[0]` 取树 → 互相覆盖/串号。

**根因（架构层面）**:

1. calc 树当前存储在 **`css_style`（每条声明的临时样式）** 上：
   `calc_trees[] / calc_tree_count / calc_tree_alloc`（见 `stylesheet.h`
   的 `struct css_style`）。
2. `css__stylesheet_style_store_calc()` 返回的是**该临时样式内的局部索引**，
   每条声明都从 0 开始，因此几乎总是 0，并被写入属性 bytecode 的 length 字段。
3. CSSEng 的样式构建是"**每条声明解析进独立临时 style，再 `merge` 进规则
   style**"。但 [`css__stylesheet_merge_style()`](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/stylesheet.c#L674)
   **只 `memcpy` 拼接 bytecode，既不合并 `calc_trees`，也不重定位（rebase）
   bytecode 里的 calc_index**。
4. 结果：合并后的规则 style 里，多个 calc 属性的 bytecode 都声称
   `calc_index = 0`，而 `calc_trees` 数组并未按属性区分 → 取树串号。

> 注：cascade 转移到 computed 时已用 `prop_id` 作为 `calc_expressions[]` 的
> key（正确），问题纯粹出在"从 stylesheet 侧 `calc_trees[calc_index]` 取源树"
> 这一步的索引冲突。

### 9.5 候选解决方案对比

**方案 A：在 `merge_style` 中合并 calc_trees 并 rebase 索引**
- 做法：merge 时把源 style 的 `calc_trees` 追加到目标，记 `base =` 目标合并前
  的 calc 数；再遍历刚拷入的 bytecode 段，把其中 calc 属性的 length 字段
  `+= base`。
- 缺点：定位"哪个 bytecode word 是 calc 的 length"需要逐 opcode 解码
  operand 布局。现有唯一的全量遍历器是 `parse/important.c` 的
  `css__make_style_important()`——一个**巨型 per-property switch**。复用它会
  复制大量易腐化的样板，新增属性时容易漏改。**脆弱、维护成本高**。

**方案 B：calc 树改为 per-sheet 全局存储（推荐 ✅）**
- 做法：把 `calc_trees / count / alloc` 从 `css_style` 上移到
  `struct css_stylesheet`。`store_calc()` 改为存入 **sheet 全局数组**并返回
  **全局单调索引**；cascade 的 `transfer_calc` 改为从 `style->sheet->calc_trees`
  读取。
- 优点：bytecode 里写入的索引本就是全局唯一的，**`merge_style` 完全无需改动**
  （拼接 bytecode 即正确）。语义清晰、改动集中在 calc 路径。
- 注意点：
  - 生命周期：树随 **sheet** 销毁（在 `css_stylesheet_destroy` 释放），不再随
    临时 style 释放。需相应移除/调整 `css__stylesheet_style_destroy` 与
    `style_create` 里对 `calc_trees` 的处理。
  - `css_stylesheet_create` 使用 `calloc`，新字段自动零初始化。
  - 估算改动文件：`stylesheet.h`（结构字段搬迁）、`stylesheet.c`
    （store_calc / create / destroy）、`select/properties/helpers.c`
    （transfer 读取源）。

**方案 C：bytecode 改存 prop_id 而非 calc_index**
- 做法：让 length 字段直接存 prop_id，省去 calc_trees 间接层。
- 缺点：**解析阶段 `css__parse_unit_specifier` 拿不到 prop_id**（它只处理
  通用 length/unit），无法在写 bytecode 时得知所属属性。**不可行**。

### 9.6 推荐结论

采用 **方案 B（per-sheet 全局存储）**：正确性最高、`merge` 无需特殊处理、
不依赖脆弱的 per-property operand 解码表。待本章评审确认后再实施。

> 当前代码状态：缺陷一、缺陷二的修复已应用并通过前两个集成用例；缺陷三
> 尚未改动逻辑（方案 B 的结构搬迁已回退，等待评审）。临时插桩（DIAG 打印）
> 将在实施阶段一并清理。

---

## 10. CSSEng 全流程与 API 梳理 + 测试覆盖分析

**目的**: 为彻底处理缺陷三（及避免遗漏其它流程），先完整梳理 CSSEng 从
"CSS 文本"到"最终求值"的所有调用流程及其公有 API，再据此核对现有
`test_calc_*` 用例的覆盖情况，定位盲区。

### 10.1 端到端流程总览

CSSEng 的一次完整使用按生命周期分为 6 个主阶段（calc 数据贯穿其中）：

```
┌──────────────────────────────────────────────────────────────────┐
│ ① 解析 Parse        CSS 文本 ──► stylesheet(bytecode + selectors)   │
│    css_stylesheet_create → append_data → data_done                 │
│    (内部: lex → parser → language → css__parse_* → bytecode;        │
│           calc: css__parse_calc_function → 递归下降 → store_calc)    │
├──────────────────────────────────────────────────────────────────┤
│ ② 选择上下文 Ctx     注册一张或多张 sheet 供选择                      │
│    css_select_ctx_create → css_select_ctx_append_sheet              │
├──────────────────────────────────────────────────────────────────┤
│ ③ 选择 + 层叠 Select 对单个节点匹配选择器并层叠                       │
│    css_select_style(ctx, node, media, inline, handler, pw, &res)    │
│    (内部: 选择器匹配 → cascade_style 遍历 bytecode →                 │
│           prop_dispatch[op].cascade → set_* 写位域 +                │
│           css__cascade_transfer_calc 搬树到 calc_expressions[pid])  │
│    产物: css_select_results(每个伪元素一个 css_computed_style)        │
├──────────────────────────────────────────────────────────────────┤
│ ④ 合成 Compose      子样式与父样式合成(继承)                          │
│    css_computed_style_compose(parent, child, cb, pw, &result)      │
│    (内部: 逐属性 prop_dispatch[i].compose; 缺陷二修复后追加 calc 搬树)│
├──────────────────────────────────────────────────────────────────┤
│ ⑤ 取值 Getters      读出某属性的 type/length/unit                    │
│    css_computed_width / css_computed_height / ...(每属性一个 getter) │
│    (unit==CSS_UNIT_CALC 时, length 字段是 calc 树的检索键)            │
├──────────────────────────────────────────────────────────────────┤
│ ⑥ calc 取树 + 求值   消费方(xGUI/foil)在布局期解析 calc               │
│    css_computed_style_get_calc(style, key) → css_calc_node*         │
│    css__calc_evaluate(expr, &ctx, &result, &unit)                  │
│    (ctx 由消费方填 viewport/cblock/font 等上下文)                    │
└──────────────────────────────────────────────────────────────────┘
   贯穿全程的树操作(内部): css__calc_deep_copy / is_equal / destroy
   生命周期收尾: css_select_results_destroy / css_computed_style_destroy
                 / css_select_ctx_destroy / css_stylesheet_destroy
```

> xGUI/foil 的真实路径是 ①②③④⑤⑥ 全链路：解析作者样式表后，对每个渲染盒
> `css_select_style` + `css_computed_style_compose`，布局时按属性 getter 拿到
> `CSS_UNIT_CALC` 再 `get_calc` + `calc_evaluate`（见
> [rdrbox-layout.c](file:///Users/gaolaihong/work/xgui/source/lib/foil/rdrbox-layout.c#L115)）。

### 10.2 各阶段公有 API 清单

| 阶段 | 公有 API | 头文件 | calc 相关内部环节 |
|-----|---------|-------|------------------|
| ① 解析 | `css_stylesheet_create` / `css_stylesheet_append_data` / `css_stylesheet_data_done` / `css_stylesheet_destroy` | [csseng-stylesheet.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/include/csseng-stylesheet.h) | `css__parse_calc_function`、`css__calc_parse`、`css__stylesheet_style_store_calc`、`css__stylesheet_merge_style` |
| ② 上下文 | `css_select_ctx_create` / `css_select_ctx_append_sheet` / `insert_sheet` / `remove_sheet` / `css_select_ctx_destroy` | [csseng-select.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/include/csseng-select.h) | — |
| ③ 选择/层叠 | `css_select_style` / `css_select_default_style` / `css_select_results_destroy` | csseng-select.h | `cascade_style`、`prop_dispatch[].cascade`、`css__cascade_transfer_calc`、`css__to_css_unit` |
| ④ 合成 | `css_computed_style_compose` / `css_computed_style_destroy` | [csseng-computed.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/include/csseng-computed.h) | `prop_dispatch[].compose`、calc 树搬运（缺陷二修复） |
| ⑤ 取值 | `css_computed_width` / `css_computed_height` / 以及全部属性 getter | csseng-computed.h | 位域 `uuuuuu tt`（缺陷一: unit 6bit） |
| ⑥ 取树/求值 | `css_computed_style_get_calc` / `css__calc_evaluate` | [csseng-computed.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/include/csseng-computed.h) / [csseng-types.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/include/csseng-types.h) | 按 `key` 索引 `calc_expressions[]` |
| 树操作 | `css__calc_deep_copy` / `css__calc_is_equal` / `css__calc_destroy` | csseng-types.h / parse/language.h | cascade/compose/arena 复用 |

### 10.3 calc 数据在各流程中的流转（关键）

```
解析: calc 文本 ──css__calc_parse──► css_calc_node 树
        └─ store_calc 存入 calc_trees[idx]，idx 写进属性 bytecode 的 length 字段
                                              ▲ 缺陷三发生点(per-declaration idx)
merge: 多条声明 bytecode 拼接 ── calc_trees 未合并、idx 未 rebase ──► 索引冲突
层叠: cascade 读 bytecode 的 idx → calc_trees[idx] → deep_copy →
        computed->calc_expressions[prop_id]   (key 改用 prop_id, 正确)
合成: child/parent 的 calc_expressions[pid] ── deep_copy ──► composed (缺陷二修复)
取值: getter 读位域 → unit=CSS_UNIT_CALC, length=prop_id (检索键)  (缺陷一修复)
求值: get_calc(style, prop_id) → calc_expressions[prop_id] →
        calc_evaluate(expr, ctx) → (value, unit)
```

三个缺陷恰好分布在流转的三个相邻环节：**取值位域（①宽度）→ 合成搬树（②）
→ 解析/merge 索引（③）**，互相独立，需逐一解决。

### 10.4 现有 `test_calc_*` 测试覆盖矩阵

> 来源：对 `Source/test/csseng/test_calc_*.c` 的 API 调用静态扫描。

| 测试文件 | ①解析 | ②上下文 | ③选择/层叠 | ④合成 | ⑤取值 | ⑥取树+求值 | 树操作 |
|---------|:----:|:------:|:--------:|:----:|:----:|:---------:|:-----:|
| `test_calc_parse.c` | ✅(冒烟) | — | — | — | — | — | — |
| `test_calc_cascade.c` | ✅(冒烟) | — | — | — | — | — | — |
| `test_calc_integration.c` | ✅(冒烟) | — | — | — | — | — | — |
| `test_calc_evaluate.c` | — | — | — | — | — | ✅(手搓树) | — |
| `test_calc_tree_ops.c` | — | — | — | — | — | — | ✅ |
| `test_calc_performance.c` | ✅(冒烟) | — | — | — | — | ✅(手搓树) | ✅ |
| `test_calc_xgui_flow.c` | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | (间接) |

说明：
- **"冒烟"** = 仅调用到 `css_stylesheet_data_done` 验证"解析不崩溃/不报错"，
  **未**继续 `css_select_style` → `get_calc` → `evaluate`，因此**并未验证 calc
  在层叠后能否被正确检索与求值**。
- `test_calc_evaluate` / `test_calc_performance` 的求值都基于**手工构造的
  calc 树**（`css_calc_node` 栈对象），**绕开了解析、层叠、取值**，所以它们
  无法暴露"位域截断 / 索引冲突 / compose 丢树"这类跨流程缺陷。
- 仅 `test_calc_xgui_flow.c`（本次新增）真正贯穿 ①→⑥ 完整链路。

### 10.5 覆盖缺口分析与结论

**核心结论：在新增 `test_calc_xgui_flow.c` 之前，③选择/层叠、④合成、⑤取值、
⑥取树 这四个阶段对 calc 的处理完全没有被任何测试覆盖。** 这正是缺陷一/二/三
长期潜伏、直到补集成测试才暴露的根本原因。

**仍存在的覆盖缺口（建议后续补充，本次不强制）**：

1. **多 sheet 层叠 + 优先级**：`append_sheet` 多张表、`!important`、origin
   优先级下 calc 的层叠覆盖行为 —— 未覆盖。
2. **inline style 路径**：`css_select_style` 的 inline 参数携带 calc —— 未覆盖。
3. **继承属性的 calc 经 compose 的父子合并**（如 `font-size: calc(...)` 影响
   子节点 em 解析）—— 未覆盖。
4. **calc 与非 calc 在同一属性上的层叠覆盖**（calc 被后续普通值覆盖、或反之）
   —— 未覆盖。
5. **生命周期/内存**：calc 树在 `stylesheet_destroy` / `results_destroy` /
   `computed_style_destroy` 下的释放无泄漏 —— 未用工具(asan/valgrind)校验。
6. **解析失败回退**：非法 calc、`store_calc` 失败返回 0（与合法索引 0 混淆，
   既有缺陷）时属性应回退为 AUTO/initial —— 未覆盖。

**对缺陷三的指导意义**：缺陷三的修复（方案 B，calc 树改 per-sheet 全局存储）
必须由"贯穿 ①→⑥ 且含**多 calc 属性**"的用例守护 —— 即
`test_calc_xgui_flow.c` 的 `test_chain_multiple_properties`。该用例当前正是
失败用例，可作为方案 B 的验收基准；建议方案 B 落地时同步补充上文第 1、3、4
项（多表/继承/覆盖）以形成回归护栏。

---

## 10.6 calc 数据流转逐阶段详解（数据结构级）

> 本节针对"calc 数据结构在六个流程中如何存在与变化"逐一作答，所有结论均
> 对照源码核对。

### 10.6.1 解析阶段：calc 如何存储于样式表

**先厘清概念：规则(rule) vs 选择器(selector) vs 声明块(declaration block)**

CSS 语法中一条**规则**由两部分组成：**一个选择器列表** + **一个声明块
`{ ... }`**。属性（声明）归**规则**所有，**单个选择器并不单独拥有属性**。

- 你写的这种形式是 **1 条规则 = 1 个选择器 + 1 个声明块**：

  ```css
  .class {            /* 选择器列表只有 .class 一个 */
      width: 10px;    /* 声明块（属于这条规则） */
      height: 100px;
  }
  ```

- "一条规则的多个选择器"指的是**逗号分隔的选择器列表**，它们**共享同一个
  声明块**：

  ```css
  .foo, .bar, h1 {    /* selectors[] = [.foo, .bar, h1] —— 3 个选择器 */
      width: 10px;    /* 唯一一个声明块，3 个选择器共享 */
      height: 100px;
  }
  ```

  对应数据结构（[stylesheet.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/stylesheet.h)）：

  ```c
  typedef struct css_rule_selector {
      css_selector **selectors;  // [.foo, .bar, h1] —— 多个选择器
      css_style     *style;      // 唯一一个 { width; height } —— 三者共享
  } css_rule_selector;
  ```

- 反例区分：下面是**两条独立规则**（各有各的 `css_rule_selector` 与各自的
  `css_style`），不是"一条规则的多个选择器"：

  ```css
  .foo { width: 10px; }    /* 规则1: selectors=[.foo], style=#1 */
  .bar { height: 20px; }   /* 规则2: selectors=[.bar], style=#2 */
  ```

**因此关于"`css_style *style` 存了什么"的准确表述**：它存的是**这一条规则的
那一个声明块**的全部属性（编译为 bytecode + calc 树）；该规则选择器列表里的
所有选择器**共享**这同一份属性集合。**并非"把所有选择器各自的属性都存进
style"**——选择器层面没有"各自的属性"这一说。

> 一句话：calc 的存储粒度是"**规则级的那个 `css_style`**"，逗号选择器只是
> 共同命中这同一份声明块，不改变存储粒度。

**样式表的层级数据结构**（[stylesheet.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/stylesheet.h)）：

```
css_stylesheet
├─ rule_count / rule_list / last_rule      （规则链表）
└─ css_rule (基类: parent/next/prev/index/items/type/ptype)
   └─ css_rule_selector (type==CSS_RULE_SELECTOR)
      ├─ css_selector **selectors;  ← 一条规则的多个选择器(逗号分隔)，共享同一 style
      ├─ css_style    *style;       ← 该规则全部声明编译成的"字节码 + calc 树"
      ├─ custom_properties / var_refs
```

```
css_style                              （每条规则一个）
├─ css_code_t *bytecode; used; allocated;   ← 所有属性声明顺序编码为 OPV 序列
├─ struct css_stylesheet *sheet;            ← 反向指针
├─ css_calc_node **calc_trees;              ← ★calc 表达式树并行数组
├─ uint32_t calc_tree_count / calc_tree_alloc;
```

**一条规则的多个属性如何组织（bytecode + OPV）**

`css_style.bytecode` 是一个 `css_code_t`（即 `uint32_t`）数组，规则声明块里的
所有属性**顺序排列**其中。每个属性占一段 = **1 个 OPV 字 + 0~N 个 operand 字**：

```
[ OPV_A ][ operand ][ operand ] [ OPV_B ] [ OPV_C ][ operand ][ operand ] ...
└──── 属性A (如 width) ────┘ └ 属性B ┘ └──── 属性C ────┘
```

- operand 个数由属性类型决定：`width`（length 类）后跟 `length, unit` 两个字；
  `display`（纯关键字）则没有 operand。
- 读取侧 `cascade_style`（[select.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/select.c#L2895)）
  顺序扫描：读 OPV → 按 opcode 分派属性回调 → 回调内 `advance_bytecode`
  跳过自己的 operand → 读下一个 OPV，直至 `used` 耗尽。

**OPV = Opcode + (P)Flags + Value**，把"哪个属性 / 什么标志 / 取哪种值"压进
一个 32bit 字（[bytecode.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/bytecode/bytecode.h#L80)）：

| 段 | 位区间 | 宽度 | 取法 | 含义 |
|----|-------|-----|------|-----|
| **Opcode** | bit 0–9 | 10 | `getOpcode = OPV & 0x3ff` | 属性号 `css_properties_e`（如 `CSS_PROP_WIDTH`） |
| **Flags** | bit 10–17 | 8 | `getFlags = (OPV>>10)&0xff` | 标志位 |
| **Value** | bit 18–31 | 14 | `getValue = OPV>>18` | 取值选择子（如 `WIDTH_SET` / `WIDTH_AUTO`） |

> 注意：opcode 在**低位**、value 在**高位**（与直觉相反）。

Flags 段两个关键位：`isImportant = flags & 0x1`（`!important`）、
`isInherit = flags & 0x2`（`inherit`）。

构造用 `buildOPV(opcode, flags, value)`；解析器经
`css__stylesheet_style_appendOPV` 写 OPV 字、`css__stylesheet_style_vappend`
追加 operand 字。例如 width（[autogenerated_width.c](file:///Users/gaolaihong/work/purc/build/DerivedSources/CSSEng/parse/autogenerated_width.c)）：

```c
css__stylesheet_style_appendOPV(result, CSS_PROP_WIDTH, 0, WIDTH_SET); // OPV 字
css__stylesheet_style_vappend(result, 2, length, unit);                // 2 个 operand 字
```

**与 calc 的关系**：calc 属性的 OPV 的 value 仍是 `WIDTH_SET`（"已设置"形态），
真正的 calc 信息在它的两个 operand 字里——`unit = UNIT_CALC`、
`length = calc 树在 calc_trees[] 的下标`。该下标写在 operand 字里，正是 §9.4
缺陷三"merge 拼接 bytecode 时下标未 rebase"的发生处。

**calc 的存储形式**：解析到 `width: calc(...)` 时——
1. `css__parse_calc_function` 递归下降构建 `css_calc_node` **表达式树**
   （节点类型见 `css_calc_node_type`：NUMBER/DIMENSION/PERCENTAGE/OPERATOR/
   FUNCTION/VAR）；
2. `css__stylesheet_style_store_calc(style, tree)` 把树指针放入
   `style->calc_trees[]`，返回其**数组下标**；
3. 该下标作为"length"、`UNIT_CALC` 作为"unit"写入 bytecode。

**`calc_trees[]` 到底挂在哪一级（精确归属）**：字段定义在 **`css_style`**
结构上，既不在 `css_stylesheet`（sheet 结构无此字段，只有解析复用的
`cached_style` 空壳），也不在 `css_selector`（一条规则的多个逗号选择器
`selectors[]` **共享同一个 `style`**）。而 `css_style` 的归属分两层：

- **解析中转期 = per-declaration（每条 `property:value` 一个）**：
  [language.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/parse/language.c#L2177)
  对**每条声明**都 `css__stylesheet_style_create` 新建一个 `css_style`，
  calc 树 store 进**这条声明自己**的 `calc_trees[0]`，下标从 0 起。
- **归并后 = per-rule（一条规则最终持有一个 `css_style`）**：
  [css__stylesheet_rule_append_style](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/stylesheet.c#L1323)
  中，规则第一条声明的 style **直接成为** `css_rule_selector->style`；
  后续每条声明走 `css__stylesheet_merge_style(rule_style, decl_style)`
  合并、随后 `css__stylesheet_style_destroy(decl_style)`。

**是否支持多个 calc 属性**：数据结构层面 `calc_trees[]` 是可增长数组，
**本应天然支持一条规则多个 calc 属性**。但归并机制导致缺陷三（§9.4）：

1. 每条 calc 声明在各自 per-declaration style 里下标都是 0，并写入 bytecode；
2. `merge_style` **只 `memcpy` 拼接 bytecode**，不合并 `calc_trees`、不 rebase
   下标；
3. 因此规则最终的 `rule_style.calc_trees` **只保留第一条 calc 声明的树**，
   而所有 calc 属性的 bytecode 都声称"下标=0" → 后续属性全部取到第一棵树。

**连带内存泄漏（同源缺陷）**：第 2 条及之后的声明 merge 完成后，其
`decl_style` 被 `css__stylesheet_style_destroy`，而该函数只
`free(style->calc_trees)`（**数组本身**），**不会** `css__calc_destroy`
数组里的每棵树 → 这些已 store 的 calc 树节点泄漏。方案 B（per-sheet 全局
存储）由于不再有"每声明独立数组 + merge"，可一并消除此泄漏。

> **理解校正小结**："声明块 → `css_style`；`calc_trees[]` 是 `css_style` 里的
> 数组，存本声明块所有 calc 属性；bytecode 只引用数组下标" —— 这个理解在
> **设计意图**层面完全正确；但**当前实现**因缺陷三，归并后只保留了第一条
> calc 声明的树，"存本声明块所有 calc 属性"尚未真正达成（方案 B 修复后达成）。

**复合属性的子值采用 calc 时如何组织**

按"在 bytecode 中的组织形态"，属性可分为**三种主要形式**。关键区分有两个
**正交维度**：①一条声明产生**几个 OPV**（即几个 prop_id）；②同一个 OPV 段内
携带**几个 `(length, unit)` 值对**。calc 树下标存在 operand 的 length 字段里，
因此一个属性"能挂几个独立 calc 值" = 它有几个可为 length 的值对。

| 形式 | 一条声明的 OPV 数 | 单个 OPV 内的值对数 | 典型属性 | 可挂 calc 值个数 | 当前 calc 支持 |
|-----|:---------------:|:-----------------:|---------|:--------------:|--------------|
| **① 通用单值属性** | 1（1 个 prop_id） | 1 个 `(len,unit)` | `width` `height` `top` `margin-left` | 1 | ✅ 解析 + 层叠 + 求值全通（缺陷修复后） |
| **② 简写属性 shorthand** | **多个**（各自 prop_id） | 每个 OPV 1 个值对 | `margin` `padding` `border` | 每个 longhand 各 1 | ⚠️ 解析时传 NULL，**子值当前不支持 calc** |
| **③ 多 operand 单属性** | 1（**1 个 prop_id**） | **多个**值对 | `border-spacing`(H,V) `background-position`(X,Y) | 同一 prop_id 下 ≥2 | ⚠️ 解析支持但**层叠未搬树**（详见③） |

bytecode 形态对比：

```
① width: 10px
   [OPV(WIDTH)] [len] [unit]                         ← 1 prop_id, 1 值对

② margin: 10px 20px   （解析期展开为 4 个 longhand OPV）
   [OPV(MARGIN_TOP)][len][unit] [OPV(MARGIN_RIGHT)][len][unit]
   [OPV(MARGIN_BOTTOM)]...      [OPV(MARGIN_LEFT)]...
   └ 不同 prop_id，各自独立 ┘

③ border-spacing: 10px 20px
   [OPV(BORDER_SPACING)] [lenH][unitH] [lenV][unitV] ← 1 prop_id, 2 值对
                         └─ H ─┘       └─ V ─┘
```

**与 calc 数组（`calc_trees[]` / `calc_expressions[]`）的对应关系**：

- **① 通用单值**：解析时 `store_calc` 给该值分配一个下标，写入它唯一的
  `(len,unit)` 的 length 字段；层叠 `transfer_calc` 把树搬到
  `calc_expressions[prop_id]`。**prop_id ↔ 一棵树，一一对应，无歧义。**
- **② 简写**：展开后的每个 longhand 是独立 prop_id，**等价于多个①**。若解析端
  放开 calc（当前传 NULL 未放开），则 `margin-top/right/...` 各自映射到自己的
  `calc_expressions[prop_id]`，仍是 prop_id ↔ 一棵树，无歧义。
  涉及文件：[margin.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/parse/properties/margin.c#L122)、
  [border.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/parse/properties/border.c#L37)。
- **③ 多 operand 单属性**：H、V 两个值对**共享同一个 prop_id**，却需要**两棵
  独立 calc 树**（两个 `calc_trees` 下标）。
  - 解析端：`border-spacing` 两个 length 都传 `result`（非 NULL）→ 已为 H、V
    各 `store_calc` 一个下标（[border_spacing.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/parse/properties/border_spacing.c#L61)）；
    `background-position` 传 NULL → 未支持。
  - 层叠端：`bs_cascade` 仅 `advance_bytecode` 读出 hlen/hunit/vlen/vunit 并
    `set_border_spacing`，**完全没有调用 `transfer_calc`**
    （[border_spacing.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/parse/properties/border_spacing.c#L21)）——
    即便解析存了树，层叠也不会搬到 computed，calc 树就此丢失。
  - 检索端：现行检索键是 **prop_id**（`calc_expressions[prop_id]`，见 Fix3 与
    `css_computed_style_get_calc`），**一个 prop_id 只有一个槽**，**无法容纳
    H、V 两棵树** → 即使补了层叠搬树，两棵树也会塌缩互相覆盖。

**症结提炼：calc 树存在两个互不对齐的"索引空间"**

`border-spacing` 的 bytecode 表示（`OPV + operand1 + operand2`，每个 operand 为
`(length, unit)`，calc 时 `unit=CSS_UNIT_CALC` / `length=calc 下标`）本身
**完全正确**，bytecode 层与 `calc_trees[]` 层天然支持"同一属性多个 calc 值"。
缺陷不在这一层，而在于**样式表侧与 computed 侧用了两个不同的索引键，二者不对齐**：

| 层 | 容器 | 索引键 | 能否区分同属性多值(H/V) | 现状 |
|----|------|-------|:---------------------:|-----|
| 样式表侧（解析产物） | `style->calc_trees[]` | **calc_index**（per-style 单调下标） | ✅ 能（H=0, V=1，各占一槽） | 正确 |
| computed 侧（层叠产物） | `computed->calc_expressions[]` | **prop_id**（Fix3 设计） | ❌ 不能（一个 prop_id 仅一槽） | 退化为单值 |

即：**解析侧用 calc_index（支持多值），computed 侧用 prop_id（退化单值）**，
从"样式表 → computed"这座桥上发生**索引空间降维**，叠加 `border-spacing`
cascade **未调 `transfer_calc`**（桥本身缺失），共同导致多 operand 属性的
calc 丢失/覆盖。

**候选解决方案（针对索引空间对齐，待评审）**

- **B1（本次采用）维持 prop_id 单槽，仅服务形式①②**：computed 侧保持
  `calc_expressions[prop_id]` 一一对应；形式③列为已知受限项，不实现其 calc。
  优点：改动面最小、完全满足 xGUI 热路径；缺点：`border-spacing`/
  `background-position` 的 calc 暂不可用。
- **B2（推荐的后续方案）computed 侧检索键改用 calc_index + 拷入时重映射
  (remap-on-copy)**：把 computed 侧的检索键从 prop_id 换成"**每个
  computed_style 内唯一的单调下标**（calc_index）"，`calc_expressions[]`
  仍是**一维指针数组**（无需二维/链式）。
  - **可行性关键**：一棵 calc 树"属于哪个属性 / 哪个 operand"的**身份，由
    "哪个标量成员持有这个 key"表达，而非由 key 的值表达**。例如
    `i.border_spacing_a` 存 Ka、`i.border_spacing_b` 存 Kb（二者已是两个独立
    标量成员 + 两个独立 6bit unit 字段，见
    [autogenerated_propget.h](file:///Users/gaolaihong/work/purc/build/DerivedSources/CSSEng/select/autogenerated_propget.h#L745)
    的 `get_border_spacing`），→ H、V 各占一棵树，天然一一对应。因此 key 只需
    "单 style 内唯一"，**不需要携带属性语义**。
  - **compose 的继承用 remap 解决**：compose 判断 child 优先/parent 回退靠
    属性值位（SET/inherit），**与 calc_index 无关**；定下源后，深拷贝
    `源.calc_expressions[Ksrc]` 得新树，在 composed 里分配**新下标 Kc**，
    把 Kc 写回 composed 对应的标量成员，并 `composed.calc_expressions[Kc]=新树`。
    继承自父辈的树拷进 composed 后即活在 composed 自己的 index 空间，身份由
    "写进了哪个成员"保住。
  - **强制实现义务（缺一即错）**：
    (a) **remap 必须覆盖逐属性回调的"原样拷贝"**——现有 per-property compose
        回调把 length 标量原样 `memcpy`，在 calc_index 方案下源下标对 composed
        是陈旧值，必须在回调之后**强制改写**该 length 成员为 Kc（prop_id 方案
        下原样拷贝恰好正确，故此前未暴露；换 calc_index 后 remap 是必须项）；
    (b) **多 operand 属性的 cascade 必须逐 operand 搬树**——`bs_cascade`
        当前根本未调 `transfer_calc`（[border_spacing.c](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/properties/border_spacing.c#L21)），
        需为 H、V 各 store→transfer 一次、各写各的标量 key；
    (c) **cascade 覆盖产生的死槽兜底**——单调计数器下，属性先写成 calc(k)、
        后被更高优先级改写成非 calc，会留下孤儿 `calc_expressions[k]`；只要
        `style_destroy` 遍历整个数组（以现有 `calc_expression_count` 为高水位）
        释放即可，是**有界瞬时浪费**而非泄漏，**无需新增结构体成员**。
  - 优点：彻底支持形式③、`calc_expressions[]` 保持一维、**不改结构体布局**；
    缺点：cascade + compose + 每个多 operand 属性都要动，改动面比 B1 大。
  - （勘误：本节早期版本曾写 B2 需"二维/链式结构"，**不准确**——一维数组 +
    换 calc_index 键即可。）
- **B3（不推荐）把多 operand 属性也拆成隐藏 longhand**：违背 CSSEng 既有
  bytecode 设计（这类属性本就是单 prop_id 多 operand），侵入面大、收益低。

> 决策：本次按 **B1** 推进（与 §9 方案 B 的 per-sheet 存储正交、可叠加），
> 优先保证形式①②正确、满足 xGUI 全流程并避免过度扩张改动面。形式③的完整
> 支持采用 **B2（calc_index + remap-on-copy）** 单独立项；它与缺陷三（A 类，
> 样式表侧 `calc_trees` 的 merge/store）是**正交的两根轴**，可分别推进、互不冲突。

**对缺陷修复 / 方案 B 的约束（重要）**：

1. 形式①②（单值 / 简写展开）用"prop_id 作 calc 检索键"是**充分且正确**的——
   xGUI/foil 布局热路径（width/height/margin/padding/top/...）全部落在这里。
2. 形式③（多 operand 单属性）存在**两个独立缺口**：层叠端未搬树 + 检索键
   无法区分同属性内多值。要完整支持，需：(a) 在该类属性的 cascade 里补
   calc 搬运；(b) 检索键从"prop_id"升级为"prop_id + operand 序号"
   （或等价的复合键）。
3. **范围结论**：本次以满足 xGUI 全流程为目标，优先保障①②的正确性（方案 B
   即服务于此）；③作为**已知受限项**记录在案，不在本次强制实现，避免过度
   扩张改动面。后续若需 `border-spacing`/`background-position` 的 calc，再按
   第 2 点单独立项。

### 10.6.2 上下文创建与多表合并阶段：是否有 calc 合并

**结论：此阶段没有任何 calc 数据结构的合并操作。**

- `css_select_ctx_create` / `css_select_ctx_append_sheet` 只是把
  `css_stylesheet*` 注册进选择上下文的表列表（按 origin/顺序排列），
  **不复制、不合并**任何 style 或 calc 树。
- 唯一与"合并"相关、且真正触及 calc 的是**解析期声明级**的
  `css__stylesheet_merge_style`（见 §10.6.1 / §9.4），与 ctx 多表注册无关。
- 多张样式表之间的"合并"语义发生在 §10.6.3 的**层叠**阶段（按优先级竞争
  写入同一个 computed style），而非数据结构的物理合并。

### 10.6.3 选择与层叠阶段：calc 在输出结果中的存在形式

**输出顶层结构 `css_select_results`**
（[csseng-select.h](file:///Users/gaolaihong/work/purc/Source/CSSEng/include/csseng-select.h#L35)）：
`css_select_style` 的产物只有**一个字段** —— 一个按**伪元素**索引的 computed
样式指针数组：

```c
typedef struct css_select_results {
    css_computed_style *styles[CSS_PSEUDO_ELEMENT_COUNT];  // 仅此一个字段
} css_select_results;
```

```
styles[ CSS_PSEUDO_ELEMENT_NONE        = 0 ]  → 元素本体的 computed 样式
styles[ CSS_PSEUDO_ELEMENT_FIRST_LINE  = 1 ]  → ::first-line   (无则 NULL)
styles[ CSS_PSEUDO_ELEMENT_FIRST_LETTER= 2 ]  → ::first-letter (无则 NULL)
styles[ CSS_PSEUDO_ELEMENT_BEFORE      = 3 ]  → ::before       (无则 NULL)
styles[ CSS_PSEUDO_ELEMENT_AFTER       = 4 ]  → ::after        (无则 NULL)
        CSS_PSEUDO_ELEMENT_COUNT       = 5    （数组长度）
```

- 每个伪元素槽**各是一个独立的 `css_computed_style`**，没有该伪元素的样式则
  该指针为 `NULL`。
- **calc 的归属粒度到"伪元素"**：每个槽的 `css_computed_style` 各自持有自己的
  `calc_expressions[]`，互不干扰；例如 `::before { width: calc(...) }` 的 calc
  树只挂在 `styles[BEFORE]` 上，与本体 `styles[NONE]` 无关。
- xGUI/foil 布局通常取 `styles[CSS_PSEUDO_ELEMENT_NONE]` 作为盒子的 computed
  样式来源。

**每个 `css_computed_style` 内 calc 的表现形式**
（[autogenerated_computed.h](file:///Users/gaolaihong/work/purc/build/DerivedSources/CSSEng/select/autogenerated_computed.h)）：

```
css_computed_style
├─ struct css_computed_style_i i;       ← 位域(type/unit) + 标量值(如 i.width)
│     · width 属性: unit 字段 6bit(缺陷一修复) 存 CSS_UNIT_CALC,
│                   i.width 存 prop_id(检索键)
├─ ... content / counters / ...
├─ css_calc_node **calc_expressions;    ← ★层叠后 calc 树并行数组(按 prop_id 索引)
├─ uint32_t calc_expression_count;
└─ next / count / bin                   （arena 复用用）
```

calc 值在此**一分为二**地存放：
- **位域 `i`**：标记"这是 calc"（`unit = CSS_UNIT_CALC`）+ 检索键
  （`i.width = prop_id`）；
- **并行数组 `calc_expressions[prop_id]`**：真正的表达式树（深拷贝）。
两者由 `prop_id` 关联，缺一不可。

**层叠如何写入 calc**（`prop_dispatch[op].cascade` → `helpers.c`）：
1. 从 bytecode 读出 `unit`（经 `css__to_css_unit` 把内部 `UNIT_CALC` 映射为
   公有 `CSS_UNIT_CALC`）；
2. 写位域：`set_width(..., value=SET, length=prop_id, unit=CSS_UNIT_CALC)`
   —— 注意 length 存的是 **prop_id（检索键）**，不是 calc 下标；
3. `css__cascade_transfer_calc`：从 `sheet style->calc_trees[calc_idx]`
   取树，`css__calc_deep_copy` **深拷贝**进
   `computed->calc_expressions[prop_id]`。

即：层叠输出里，**calc 树以"按 prop_id 索引的深拷贝"形式挂在
`css_computed_style.calc_expressions[]` 上**，与位域中的 `CSS_UNIT_CALC`
标记一一对应。多表/多规则竞争时，谁赢得层叠，谁的 calc 树就被写入该槽。

### 10.6.4 合成阶段：calc 数据结构的变化

`css_computed_style_compose(parent, child, cb, pw, &result)` 产出**新的**
`css_computed_style composed`：

1. 逐属性 `prop_dispatch[i].compose(parent, child, composed)`：这些回调
   **只搬运位域**（type/length/unit）——也就是说 composed 的位域会正确带上
   `unit=CSS_UNIT_CALC`、`length=prop_id`；
2. **但 calc 树（`calc_expressions[]`）不在位域里**，逐属性回调不会搬它
   —— 这就是 §9.3 缺陷二：composed 会拿到"标记是 calc、却没有树"的半成品；
3. 缺陷二的修复：在属性循环后统一遍历 prop_id，按"child 优先、回退 parent"
   把源 `calc_expressions[i]` **深拷贝**进 `composed->calc_expressions[i]`。

**变化小结**：合成阶段 calc 树经历一次**深拷贝迁移**（从 child/parent 到
composed），生命周期归属新的 composed 样式；位域同步带上 calc 标记与检索键。

### 10.6.5 取值阶段：calc 树的存在形式

取值 getter（如 `css_computed_width`）**只读位域、不碰 calc 树、不求值**：

```c
uint8_t css_computed_width(style, &length, &unit){ return get_width(...); }
// get_width: 仅 *length = i.width(=prop_id); *unit = bits>>2(=CSS_UNIT_CALC);
//            return type(=SET)
```

因此在取值阶段：
- calc 树**原封不动**仍躺在 `style->calc_expressions[prop_id]`；
- getter 的产出只是三元组 `(type=SET, unit=CSS_UNIT_CALC, length=prop_id)`，
  其中 `length` 是后续取树用的**检索键**，而非数值。

> 设计原因：求值需要 viewport/containing-block/font-size 等**布局期上下文**，
> 样式层的 getter 拿不到，故 getter 绝不内部求值。

### 10.6.6 calc 取树与求值流程逻辑（详细）

消费方（xGUI/foil 布局期）分两步：

**第一步 取树** —
[css_computed_style_get_calc](file:///Users/gaolaihong/work/purc/Source/CSSEng/select/computed.c#L3684)：

```c
css_calc_node *css_computed_style_get_calc(style, prop_id){
    if (!style || !style->calc_expressions) return NULL;
    if (prop_id >= style->calc_expression_count) return NULL;
    return style->calc_expressions[prop_id];   // 用 getter 返回的 length 作键
}
```

**第二步 求值** —
[css__calc_evaluate](file:///Users/gaolaihong/work/purc/Source/CSSEng/parse/properties/calc.c#L788)
对表达式树做**递归后序求值**，每个节点产出 `(int32_t result, uint32_t unit)`
（定点数，`CSS_RADIX_POINT`）：

| 节点类型 | 求值规则 |
|---------|---------|
| `NUMBER` | `(value, 视作 PX/无量纲)` |
| `DIMENSION` | `(value, 原始 unit)` 如 px/vh/em |
| `PERCENTAGE` | `(value, CSS_UNIT_PCT)`（**不在此解析为 px**） |
| `VAR` | 应在 compose 期解析；此处仅回退 fallback，否则 `CSS_INVALID` |
| `OPERATOR +/-` | 两操作数 unit 相同、或一方为 PX(无量纲)才合法；结果取非 PX 的那个 unit |
| `OPERATOR *` | 必须一方无量纲(PX)；int64 定点乘；结果取另一方 unit |
| `OPERATOR /` | 除数无量纲→保留被除数 unit；同 unit 相除→无量纲(PX)；除零 `CSS_INVALID` |
| `FUNCTION` | `min/max/clamp`：求值全部参数后取极值/钳制 |

**求值上下文** `css_calc_context`（消费方填充）：
`containing_block_width/height`、`cblock_width/height`、
`viewport_width/height`、`font_size`、`root_font_size`、`line_height`、
`density`。

**关键边界**：`css__calc_evaluate` **保留** `%`、`vh`、`vw` 等单位
（如 `calc(100% - 40px)` 返回 `(value, CSS_UNIT_PCT)`，测试
`test_chain_width_percentage_minus_px` 已断言），**最终换算为 px** 由消费方
完成（xGUI 的 `normalize_used_length`），CSSEng 不在 evaluate 内做百分比/视口
单位到像素的归一。这使得求值层与具体渲染上下文解耦。

---

## 11. 评审结论与实施方案（calc 全面支持）

**状态**: ✅ 评审通过（本章为权威结论）。本章**取代** §9.6 / §10.6.1 中
"本次仅按 B1（prop_id 单槽、形式③受限）推进"的临时决定。评审确定：采用
**统一的 calc_index 检索键 + 拷入时重映射（remap-on-copy）** 模型，**完整支持
所有属性形式的 calc**（基本属性、简写属性、单属性多 operand），不留遗漏，并
连带修复缺陷二。

### 11.1 评审采纳的总原则

1. **单一索引模型贯穿全程**：calc 树在每一层容器里都用"**该容器内唯一的单调
   下标 calc_index**"检索；树的**属性/operand 身份由"哪个标量成员持有这个
   key"承载**，而非由 key 的值承载。`calc_trees[]` 与 `calc_expressions[]`
   全部保持**一维指针数组**，**不改结构体布局**。
2. **跨容器一律深拷贝 + 重映射**：解析→层叠、层叠→合成，每次跨容器都深拷贝
   calc 树，并在目标容器内**重新分配 calc_index、写回对应标量成员**。
3. **全属性形式无遗漏**：①基本单值、②简写（展开为 longhand）、③单属性多
   operand 三类都要打通解析、层叠、合成、取值、求值全链路。

### 11.2 五个方向 → 落地设计

> 下述为设计与改动点说明（代码当前仍冻结，待本章批准后实施）。

**方向 1 — 解析阶段：bytecode 与 `calc_trees[]` 建立一一对应（杜绝全指向 0）**

- 根因回顾（§9.4）：每条声明用独立临时 `css_style`，`store_calc` 各自从 0 起；
  `css__stylesheet_merge_style` 只 `memcpy` bytecode，不合并 `calc_trees`、
  不 rebase 下标 → 多 calc 属性全部 `calc_index=0`、互相覆盖（且泄漏）。
- 采纳机制：**calc 树改为 per-sheet 全局存储**（§9.5 方案 B）。
  `store_calc` 存入 `css_stylesheet` 级数组、返回**sheet 全局单调下标**；
  bytecode operand.length 写该全局下标。`merge_style` 拼接 bytecode 即天然
  正确（下标本就全局唯一），**无需 rebase、无需改 merge**，并一并消除
  §10.6.1 记录的合并泄漏。
- 涉及：`select/stylesheet.h`（字段迁移到 sheet）、`select/stylesheet.c`
  （`store_calc` / `create` / `destroy`）、解析端写下标处。
- 备选（不采纳）：merge 时合并 `calc_trees` 并 rebase bytecode 下标——需复用
  `important.c` 的巨型 operand 解码 switch，脆弱、维护差。

**方向 2 — 层叠阶段：生成 `css_computed_style` 时深拷贝，标量成员引用
calc_index（而非 prop_id）**

- 现状（Fix3）：cascade 往属性标量 length 写的是 **prop_id**，
  `calc_expressions[]` 按 prop_id 索引 → 单属性多 operand 必然塌缩。
- 改为：`css__cascade_transfer_calc` 深拷贝源树后，在 `computed` 内
  **分配 computed-local calc_index Kc**，`calc_expressions[Kc] = 树`，并把
  **Kc 写回该属性/该 operand 的标量 length 成员**。
- 多 operand 属性逐 operand 各执行一次（H→Ka、V→Kb）。
- 涉及：`select/properties/helpers.c`（撤销 Fix3 的 prop_id 写法、改写
  calc_index）、各 length 类 cascade 辅助函数。

- **孤儿树治理：采用 reclaim-on-overwrite（覆盖即回收）**。层叠对同一节点
  按多条规则依次写入，后写覆盖先写；若某属性标量成员旧值的 unit 是
  `CSS_UNIT_CALC`，覆盖前会留下无人引用的旧树（孤儿）。机制：在每个 length
  cascade helper **写新值之前**，先读旧标量值，若旧 unit==CALC 则
  `css__calc_destroy(calc_expressions[旧index])` 并置 NULL，再写新值；多
  operand 逐 operand 处理。
  - 复杂度：单点 **O(1)/次**（读旧→判 CALC→free→写新），逻辑简单；唯一要求
    是 helper 能"先读后写"（现有泛型 helper 仅持 setter `fun`，需补读旧值的
    途径）。改动面 = ~7 个 length cascade helper + 多 operand 的 cascade。
  - 不重建索引：destroy 旧槽后置 NULL，**不缩容、不搬移、不 reindex**；单调
    计数器照常分配新 index。
  - **等价备选：sweep 原地释放**（cascade 收尾一次 O(n) 扫描，free 掉无活
    引用的槽并置 NULL）。同样**不 reindex**，且只改 1 处（cascade 收尾），
    但 cascade 期峰值内存略高。两者均保证最终 computed 零孤儿。
  - **明确排除：sweep 压缩（compaction）**——前移活树 + 重新编号 + 改写所有
    标量 key + 可能 realloc，是唯一需要 **reindex + 数据重排**的变体，收益小、
    成本高，不采用。

**方向 3 — 合成阶段：remap，拷贝后为每个表达式重建 calc_index**

- compose 判断 child 优先/parent 回退靠属性值位（SET/inherit），**与
  calc_index 无关**；定下源后：深拷贝 `源.calc_expressions[Ksrc]` → 在
  `composed` 分配新下标 Kc → `composed.calc_expressions[Kc]=新树` → **把 Kc
  写回 composed 对应标量成员**。
- **强制项**：逐属性 compose 回调会把 length 标量**原样拷贝**（旧 index 对
  composed 是陈旧值），故 remap 必须在回调之后**强制改写**该成员为 Kc。
- 涉及：`select/computed.c`（`css_computed_style_compose` 末尾的统一 remap
  循环，替换缺陷二修复时的"按 prop_id 深拷贝"为"按 calc_index 深拷贝 +
  写回标量"）。

**方向 4 — 覆盖所有属性形式的 calc（无遗漏）**

- ① 基本单值（width/height/top/margin-left/...）：方向 1+2+3 完成即通。
- ② 简写（margin/padding/border/...）：放开解析端 calc——当前
  `css__parse_unit_specifier(..., NULL)` 传 NULL 禁用了 calc；改为传 `result`
  使各 longhand 支持 calc（展开后等价多个①）。涉及
  `parse/properties/margin.c`、`padding.c`、`border*.c` 等。
- ③ 单属性多 operand（border-spacing/background-position/...）：
  (a) 解析端两个 length 都传 `result`（border-spacing 已是，
      background-position 需放开）；
  (b) 该类属性 cascade **补 `transfer_calc`**，逐 operand 搬树（`bs_cascade`
      当前完全未搬）；
  (c) 取值/求值：getter 已返回多个 length（如 `hlength/vlength`），各自携带
      自己的 calc_index 作键，消费方对每个 length 分别 `get_calc + evaluate`。
- 需要**系统性盘点**所有 length/可 calc 的属性解析器，逐一确认 calc 分支已开
  且 cascade 已搬树，避免遗漏。

**方向 5 — 修复缺陷二：层叠与合成后为每个属性正确提供表达式**

- 缺陷二（§9.3）的修复并入方向 3 的 remap 循环：compose 末尾统一把 calc 树
  按 calc_index 深拷贝进 composed 并写回标量键，确保 composed（xGUI 布局实际
  消费的 `styles[NONE]`，见 §10.6 与 xGUI `udom.c` 消费链）持有完整 calc 树，
  `get_calc` 不再返回 NULL。

### 11.3 实施计划（分阶段，每阶段独立可验证）

> 原则：小步提交、每步跑回归；先打通①②（xGUI 热路径），再补③。

- **阶段 0（已完成并保留）**：缺陷一（unit 位宽 5→6，`select_config.py`）；
  缺陷二的初版 compose 搬树（将在阶段 3 升级为 remap）。
- **阶段 1 — 解析侧唯一索引（方向 1）**：calc 树迁 per-sheet 全局存储；
  `store_calc` 返回全局下标；`stylesheet_destroy` 释放；移除 `css_style` 上
  的旧 calc 字段及其 create/destroy 处理。验收：`test_calc_xgui_flow` 的
  `test_chain_multiple_properties` 中各属性取到**各自**的源树（DIAG 下标互异）。
- **阶段 2 — 层叠侧 calc_index 键（方向 2）**：helpers.c 改写为分配 computed
  -local index + 写回标量；撤销 Fix3 的 prop_id 写法。验收：单值多属性
  width/height/margin 同规则各自求值正确。
- **阶段 3 — 合成侧 remap（方向 3 + 方向 5）**：compose 末尾 remap 循环；
  确保 composed 持树。验收：经 `css_computed_style_compose` 后
  `get_calc + evaluate` 全部正确（覆盖继承自 parent 的 calc）。
- **阶段 4 — 简写属性放开（方向 4②）**：margin/padding/border 等解析端传
  `result`。验收：`margin: calc(...) calc(...)` 四 longhand 各自求值正确。
- **阶段 5 — 多 operand 属性（方向 4③）**：解析放开 + cascade 逐 operand
  搬树 + 取值/求值贯通。验收：`border-spacing: calc calc` 的 H/V 各自正确；
  `background-position` 同理。
- **阶段 6 — 全属性盘点与收尾**：遍历属性解析器确认无遗漏；清理所有临时
  DIAG；跑全量 calc 回归 + （建议）asan/valgrind 无泄漏。

### 11.4 测试与验收策略

- **回归基线**：`test_calc_evaluate / parse / cascade / integration / tree_ops`
  全绿。
- **全链路守护**：`test_calc_xgui_flow`（select→compose→get_calc→evaluate），
  其中 `test_chain_multiple_properties` 为缺陷三验收基准。
- **新增用例（建议，配合各阶段）**：
  1. 简写属性子值 calc（margin/padding 四边各 calc）；
  2. 单属性多 operand calc（border-spacing H/V 各 calc）；
  3. 继承经 compose 的 calc（父 `font-size: calc()` 影响子 em；父值经 remap
     正确下传）；
  4. calc 与非 calc 在同属性上的层叠覆盖（高优先级非 calc 覆盖低优先级 calc，
     反之）；
  5. 内存：`stylesheet_destroy / results_destroy / computed_style_destroy`
     下 calc 树无泄漏（asan/valgrind）。
- 覆盖矩阵目标：补齐 §10.4 中标注的③④⑤⑥盲区与第 1/3/4/5 项缺口。

### 11.5 风险与缓解

- **生成器/位域**：方向 1/2/3 不改生成器配置（unit 位宽已在阶段 0 处理），
  只动手写 C 与 `select_config.py` 之外的代码；如需再动位宽须经评审。
- **生命周期**：per-sheet 存储使 calc 树随 sheet 销毁；需确认 inline style、
  sheet 重解析/编辑路径不产生悬挂或累积（阶段 1 重点校验）。
- **孤儿树**：computed 侧单调 index 在被覆盖时会留下无人引用的旧树。已采纳
  **reclaim-on-overwrite**（方向 2）即时回收，保证 computed 最终零孤儿，且
  **不重建索引**；`destroy` 仍遍历 `calc_expression_count` 高水位全量释放作为
  最后兜底（双保险，不会重复释放，因回收后置 NULL）。
- **改动面**：方向 4 涉及多个属性解析器，采用"逐属性盘点 + 分阶段"控制风险，
  每步独立回归。

### 11.6 与既有章节的关系

- 本章为最终结论；§9.5/§9.6、§10.6.1 的 B1/B2/B3 讨论保留作为**推导过程**，
  但**实施以本章为准**（B1 的"形式③受限"不再适用，改为方向 4③ 完整支持）。

---

## 附录 A: 示例表达式解析

### A.1 简单 calc

**输入**: `calc(100px + 50%)`

**AST**:
```
OPERATOR('+')
├─ DIMENSION(100px)
└─ PERCENTAGE(50%)
```

---

### A.2 嵌套 calc

**输入**: `calc(calc(100px + 10%) - 5em)`

**AST**:
```
OPERATOR('-')
├─ OPERATOR('+')
│  ├─ DIMENSION(100px)
│  └─ PERCENTAGE(10%)
└─ DIMENSION(5em)
```

---

### A.3 min 函数

**输入**: `min(100vw, 500px)`

**AST**:
```
FUNCTION(min)
├─ DIMENSION(100vw)
└─ DIMENSION(500px)
```

---

### A.4 clamp 函数

**输入**: `clamp(200px, 50%, 800px)`

**AST**:
```
FUNCTION(clamp)
├─ DIMENSION(200px)   /* min */
├─ PERCENTAGE(50%)    /* val */
└─ DIMENSION(800px)   /* max */
```

---

### A.5 var 函数

**输入**: `var(--main-color, #ff0000)`

**AST**:
```
VAR
├─ var_name: "--main-color"
└─ fallback: DIMENSION(#ff0000)
```

---

## 附录 B: 求值示例

### B.1 基本求值

**上下文**:
```cpp
css_calc_context = {
    .cblock_width = 1000,   /* 包含块宽度 1000px */
    .viewport_width = 1920, /* 视口宽度 1920px */
};
```

**表达式**: `calc(100px + 50%)`

**求值过程**:
```
1. 求值左子树：100px → 100
2. 求值右子树：50% → 50% (保留百分比)
3. 应用加法：100 + (50% of 1000) = 100 + 500 = 600
4. 返回：result = 600, unit = CSS_UNIT_PX
```

---

### B.2 响应式单位求值

**表达式**: `calc(10vw + 2em)`

**上下文**:
```cpp
css_calc_context = {
    .viewport_width = 1920,  /* 1920px */
    .font_size = 16,         /* 16px */
};
```

**求值过程**:
```
1. 求值 10vw: 10 * 1920 / 100 = 192
2. 求值 2em: 2 * 16 = 32
3. 应用加法：192 + 32 = 224
4. 返回：result = 224, unit = CSS_UNIT_PX
```

---

## 附录 C: 参考资料

- [CSS Values and Units Module Level 4](https://www.w3.org/TR/css-values-4/)
- [CSS Typed OM Level 1](https://www.w3.org/css-houdini/drafts/css-typed-om/)
- [WAPCAPlet Tokenizer](https://github.com/parallax/WAPCAPlet)

---

**文档结束**

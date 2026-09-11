# CSS 自定义属性（CSS 变量）实现分析文档

**文档版本**: 1.0  
**分析日期**: 2026-07-12  
**分析对象**: `work/purc/Source/CSSEng` 全量代码

---

## 目录

1. [概述与关键文件](#1-概述与关键文件)
2. [核心数据结构](#2-核心数据结构)
3. [解析流程](#3-解析流程)
4. [层叠/级联流程](#4-层叠级联流程)
5. [合成流程（继承）](#5-合成流程继承)
6. [var() 解析流程](#6-var-解析流程)
7. [计算与应用](#7-计算与应用)
8. [两阶段完整路径对比](#8-两阶段完整路径对比)
9. [现有问题与修复方案](#9-现有问题与修复方案)
10. [修改计划](#10-修改计划)

---

## 1. 概述与关键文件

### 1.1 功能概述

CSS 自定义属性（Custom Properties，即 `--*` 变量）是 CSS 规范（CSS Custom Properties for Cascading Variables Module Level 1）定义的核心特性。该引擎的实现涵盖了：

- **自定义属性声明**：`--my-color: red` 的解析与存储
- **var() 引用**：`color: var(--my-color)` 的检测与延迟展开
- **层叠**：origin/specificity/importance 优先级竞争
- **继承**：父子元素间自定义属性的传递与覆盖
- **var() VS 非 var 优先级**：同一属性同时有常规声明和 var() 引用时的竞争

### 1.2 关键文件

| 文件 | 职责 |
|---|---|
| `parse/language.c` | `--*` 属性与 `var()` 引用的识别、序列化、存储 |
| `parse/properties/custom_property.c` | 桩函数（不参与实际解析） |
| `select/select.c` | 级联（cascade）阶段的 custom_properties/var_refs 处理 |
| `select/computed.c` | var() 递归解析、应用、合成（compose） |
| `select/arena.c` | 样式共享比较（内联化） |
| `select/select.h` | `css_select_state` 定义（含 var_ref 优先级跟踪数组） |
| `select/stylesheet.h` | `css_rule_selector` 定义（含 `custom_properties` 和 `var_refs` 字段） |
| `select/stylesheet.c` | `css__stylesheet_rule_append_custom_property/var_ref` 存储 |
| `include/csseng-computed.h` | 公共 API：`css_computed_custom_property()` / `css_computed_custom_property_resolve()` 等 |

---

## 2. 核心数据结构

### 2.1 规则级数据结构（解析阶段产出）

在 `select/stylesheet.h` 中定义的 `css_rule_selector`：

```c
typedef struct css_rule_selector {
    css_rule base;

    css_selector **selectors;
    css_style *style;

    // 自定义属性声明（--*）
    uint32_t custom_property_count;
    struct css_custom_property_decl *custom_properties;

    // var() 函数引用
    uint32_t var_ref_count;
    struct css_var_ref_decl *var_refs;
} css_rule_selector;
```

对应的声明结构体：

```c
// 每条 --* 声明的原始数据（在 css_rule_selector 中）
typedef struct css_custom_property_decl {
    lwc_string *name;     // 如 "--my-color"
    lwc_string *value;    // 原始 token 序列化字符串，如 "red"
    uint8_t important;    // 是否 !important
} css_custom_property_decl;

// 每条 var() 引用的原始数据（在 css_rule_selector 中）
typedef struct css_var_ref_decl {
    lwc_string *property_name;  // 如 "color"
    lwc_string *value;          // 原始表达式，如 "var(--my-color, blue)"
    uint16_t property_index;    // CSS_PROP_COLOR 等枚举值
    uint8_t important;          // 是否 !important
} css_var_ref_decl;
```

### 2.2 计算级数据结构（层叠阶段产出）

在 `include/csseng-computed.h` 中定义的 `css_computed_style` 相关结构：

```c
// 层叠后的自定义属性条目（在 css_computed_style 中）
typedef struct css_computed_custom_property_item {
    lwc_string *name;
    lwc_string *value;
    uint32_t specificity;
    uint8_t origin;
    uint8_t important;
} css_computed_custom_property_item;

// 层叠后的 var() 引用条目（在 css_computed_style 中）
typedef struct css_computed_var_ref_item {
    lwc_string *property_name;
    lwc_string *value;
    uint16_t property_index;
    uint32_t specificity;
    uint8_t important;
    uint8_t origin;
} css_computed_var_ref_item;

// prop_specificity_map —— 记录非 var 声明的 specificity/origin
// 用于 var() 解析时与 var 值进行优先级竞争
typedef struct css_computed_prop_specificity {
    uint16_t property_index;  // CSS_PROP_* longhand
    uint8_t  origin;
    uint32_t specificity;
} css_computed_prop_specificity;
```

### 2.3 级联状态中的辅助数组

在 `select/select.h` 的 `css_select_state` 中：

```c
typedef struct css_select_state {
    ...
    uint32_t *var_ref_specificity;  // 每个 var_ref 的 specificity
    uint8_t  *var_ref_origin;       // 每个 var_ref 的 origin
    uint8_t  *var_ref_important;    // 每个 var_ref 的 important
    ...
} css_select_state;
```

这些数组与 `state.computed->var_refs[]` 一一对应，用于在层叠时比较 var_ref 的优先级。

---

## 3. 解析流程

### 3.1 自定义属性 `--*` 的解析

**入口**: `parseProperty()` in `parse/language.c` (L706-L759)

**流程**:

```
CSS token 流
  │
  └─ handleDeclaration()
       │
       └─ parseProperty()
            │
            ├─ 检查属性名是否以 "--" 开头
            │
            ├─ 遍历后续所有 token，序列化为原始字符串
            │   ├─ FUNCTION token → 追加 "("
            │   ├─ HASH token    → 追加 "#"
            │   ├─ URI token     → 追加 "url(" ... ")"
            │   ├─ PERCENTAGE    → 追加 "%"
            │   ├─ S (空白)      → 跳过（多空白折为一个空格）
            │   └─ 其他 token    → 追加 data 文本
            │
            ├─ 裁剪首尾空白
            │
            ├─ css__parse_important() → 解析 !important
            │
            └─ css__stylesheet_rule_append_custom_property()
                 → 存入 rule->custom_properties[]
```

**关键特征**:
- 值以**原始字符串**存储，不做任何语法校验
- `parse/properties/custom_property.c` 中的 handler 是空桩函数（返回 `CSS_INVALID`），仅占位 `property_handlers[]` 索引

### 3.2 var() 函数引用的检测与存储

**入口**: `parseProperty()` in `parse/language.c` (L767-L882)

**流程**:

```
parseProperty()
  │
  ├─ 先扫描所有 token，查找 FUNCTION("var")
  │
  ├─ 若找到 var():
  │   ├─ 遍历全部 token，序列化为原始字符串（同 --* 序列化逻辑）
  │   ├─ 解析 !important
  │   ├─ 不调用属性 handler（如 parse_color 不会被调）
  │   └─ css__stylesheet_rule_append_var_ref()
  │        → 存入 rule->var_refs[]，property_index 记录 CSS_PROP_* 枚举
  │
  └─ 若未找到 var():
       └─ 走正常属性解析：handler(c, vector, ctx, style)
```

**关键特征**:
- 包含 `var()` 的属性值**整个作为原始字符串**存储，不解析为字节码
- 正常不含 var() 的属性通过 handler 编译为字节码（OPV 序列），保存在 `rule->style` 中
- 同一条规则可以有多个 var_ref（不同属性各自独立）

---

## 4. 层叠/级联流程

### 4.1 整体处理顺序

**入口**: `css_select_style()` in `select/select.c` (L1488-L1670)

```
对于每个匹配的选择器链（match_selector_chain），按此顺序执行：

match_selector_chain()
  │
  ├─ 1. cascade_style(r->style, state)       → 常规字节码属性层叠
  │     调用 prop_dispatch[op].cascade() → 各 handler 内部调 css__outranks_existing()
  │
  ├─ 2. cascade_custom_properties(r, state)  → --* 自定义属性层叠
  │     调用 outranks_custom_property()
  │
  └─ 3. cascade_var_refs(r, state)            → var() 引用层叠
      调用内联的 outranks 逻辑
```

在三者中，**任意一个失败都不影响其他两个**，同一规则内三个路径独立并发出错误。

### 4.2 常规属性的层叠 (css__outranks_existing)

**入口**: `css__outranks_existing()` in `select/select.c` (L3475-L3587)

优先级矩阵：

```
           │ UA,-  UA,i  USER,-  USER,i  AUTHOR,-  AUTHOR,i
           │--------------------------------------------------
UA     ,-  │  S     S      Y      Y        Y         Y
UA     ,i  │  S     S      Y      Y        Y         Y
USER   ,-  │  -     -      S      Y        Y         Y
USER   ,i  │  -     -      -      S        -         -       ← USER !important 胜过一切
AUTHOR ,-  │  -     -      -      Y        S         Y
AUTHOR ,i  │  -     -      -      Y        -         S

- = 保留现有   Y = 应用新的   S = 比较 specificity（同 specificity 则后定义赢）
```

关键规则：
- UA 层的 `!important` 被忽略（仅比较 specificity）
- USER 层 `!important` 不可被 AUTHOR 覆盖（符合 CSS 规范）
- 同 origin 同 importance 时 specificity 决定；同 specificity 时后定义的赢（hash 链的插入顺序保证）

### 4.3 自定义属性的层叠 (cascade_custom_properties)

**入口**: `cascade_custom_properties()` in `select/select.c` (L3254-L3319)
**优先级判断**: `outranks_custom_property()` in `select/select.c` (L3220-L3252)

优先级逻辑与 `css__outranks_existing()` 一致。

结果存入 `state.computed->custom_properties[]`，每个条目保存：
```c
out->specificity = state->current_specificity;
out->origin      = state->current_origin;
out->important   = decl->important != 0;
```

### 4.4 var() 引用的层叠 (cascade_var_refs)

**入口**: `cascade_var_refs()` in `select/select.c` (L3323-L3449)

结果存入 `state.computed->var_refs[]` 和三个并行辅助数组：

```c
state.var_ref_specificity[found] = state->current_specificity;
state.var_ref_origin[found]      = state->current_origin;
state.var_ref_important[found]   = decl->important != 0;
```

这些辅助数组用于后续层叠中比较同一 var_ref 来自不同规则的优先级。

### 4.5 prop_specificity_map 的构建

**入口**: `css_select_style()` in `select/select.c` (L1587-L1659)，在 `parent==NULL` 判断之前

**目的**: 记录"非 var 声明"对属性的 specificity/origin，用于 var() 解析时与"var() 声明"竞争。

**构建逻辑**:
```
1. 遍历所有 var_refs，标记被引用的属性（shorthand 展开为 longhand）
2. 对每个标记属性，检查 state.props[][NONE].set 是否为 true
3. 若已设置，记录 (property_index, origin, specificity) 到 prop_specificity_map[]
```

**使用方式**:
在 `css__cascade_style_unconditional()` (computed.c L376-L433) 中：
```
1. 从 prop_specificity_map 填充 state.props[][]
2. 调用 prop_dispatch[op].cascade() → css__outranks_existing()
3. var() 的声明的 specificity 与 map 中的非 var 值比较
```

---

## 5. 合成流程（继承）

### 5.1 设计架构

`css_select_style()` 产生的是**部分计算样式**（partial computed style）——不参考父元素。注释明确说明（select.c L1202-L1207）：

> *"In computing the style, no reference is made to the parent node's style. Therefore, the resultant computed style is not ready for immediate use... Use `css_computed_style_compose()` to obtain a fully computed style."*

合成由客户端调用 `css_computed_style_compose()` 完成。

### 5.2 css_computed_style_compose() 流程

**入口**: `css_computed_style_compose()` in `select/computed.c` (L1265-L1639)

```
compose(parent, child, cb, pw, &result)
  │
  ├─ 1. 创建 composed 空样式
  │
  ├─ 2. 逐属性 compose() → 继承父元素（prop_dispatch[op].compose）
  │
  ├─ 3. calc() 表达式树搬运与索引重映射
  │
  ├─ 4. 自定义属性继承
  │   ├─ 遍历 parent->custom_properties，全部拷贝到 composed
  │   │   └─ specificity/origin/important 置 0
  │   │
  │   ├─ 遍历 child->custom_properties：
  │   │   ├─ 找到同名的 → 覆盖 value
  │   │   ├─ 值为 NULL  → 从结果中删除该变量
  │   │   └─ 找不到     → 追加新条目
  │   │   └─ 所有条目的 specificity/origin/important 置 0
  │   └─ composed->custom_property_count / custom_properties 赋值
  │
  ├─ 5. var_refs 复制（若 child 有）
  │   ├─ calloc + memcpy 逐个字段复制
  │   ├─ specificity/origin/important 完整保留（与 clone 不同！）
  │   └─ prop_specificity_map 同步复制
  │
  ├─ 6. css__resolve_var_refs_atomic(&composed)     ← ★ var() 解析
  │
  └─ 7. css__compute_absolute_values(parent, ...)    ← 绝对值计算
```

### 5.3 关键发现：clone 与 compose 的 var_ref 复制不一致

| 字段 | `css__computed_style_clone()` | `css_computed_style_compose()` |
|---|---|---|
| property_name | ✅ 复制 | ✅ 复制 |
| value | ✅ 复制 | ✅ 复制 |
| property_index | ✅ 复制 | ✅ 复制 |
| specificity | ❌ **丢失**（calloc 为 0） | ✅ 复制 |
| important | ❌ **丢失**（calloc 为 0） | ✅ 复制 |
| origin | ❌ **丢失**（calloc 为 0） | ✅ 复制 |

clone 的调用路径仅在 `css__resolve_var_refs_atomic()` 中使用，且解析时读取的是原始 `src` 而非 clone 产物，因此当前不影响正确性。但两者不一致是代码质量问题。

### 5.4 自定义属性合成时优先级信息丢失

```c
// computed.c L1478-L1482: 父元素变量拷贝到 composed
out[out_count].specificity = 0;
out[out_count].origin      = 0;
out[out_count].important   = 0;

// computed.c L1542-L1546: 子元素变量拷贝到 composed（同样的清零）
out[out_count].specificity = 0;
out[out_count].origin      = 0;
out[out_count].important   = 0;
```

**影响评估**：当前 var() 解析流程 `css__resolve_var_value()` 仅通过 `css__find_custom_property()` 查找变量值，不依赖 specificity/origin/important。优先级竞争依赖的是 `prop_specificity_map`，因此 **当前无实际影响**。

---

## 6. var() 解析流程

### 6.1 css__resolve_var_refs_atomic()

**入口**: `css__resolve_var_refs_atomic()` in `select/computed.c` (L862-L932)

```
resolve_var_refs_atomic(style)
  │
  ├─ 若 style->var_refs == NULL || var_ref_count == 0 → 直接返回
  │
  ├─ css__computed_style_clone(src, &candidate)  → 创建候选样式
  │
  ├─ 遍历每个 var_ref：
  │   ├─ 跳过 property_name 或 value 为 NULL 的条目
  │   │
  │   ├─ lwc_string → cstring
  │   ├─ css__resolve_var_value(candidate, input, ...) → 递归展开
  │   │
  │   ├─ 若解析成功且有结果：
  │   │   └─ css__apply_resolved_property(candidate, ...) → 应用解析值
  │   │
  │   └─ 若解析失败（不可解析的变量且无 fallback）：
  │       └─ 跳过，不使用该属性的 var() 值（保留之前层叠的非 var 值）
  │
  ├─ css_computed_style_destroy(src)
  └─ *style = candidate
```

### 6.2 css__resolve_var_value() 递归解析

**入口**: `css__resolve_var_value()` in `select/computed.c` (L499-L698)

```
resolve_var_value(style, input, stack, stack_len, depth, &output)
  │
  ├─ tokenize input 字符串 → vector
  │
  ├─ 遍历 token：
  │   ├─ 非 FUNCTION  token → 追加到输出缓冲区
  │   │
  │   └─ FUNCTION("var"):
  │       ├─ 读取变量名（必须是 IDENT 且以 "--" 开头）
  │       │
  │       ├─ 扫描参数：查找逗号（fallback 分隔符）和右括号位置
  │       │
  │       ├─ 循环检测：css__stack_contains(stack, len, var_name)？
  │       │   └─ 若已在栈中 → 返回 CSS_INVALID（预备走 fallback）
  │       │
  │       ├─ css__find_custom_property(style, var_name)？
  │       │   ├─ 找到 → 递归 resolve_var_value() 展开值
  │       │   │          （压入 stack，depth+1）
  │       │   └─ 未找到 → CSS_INVALID（预备走 fallback）
  │       │
  │       ├─ 若上一步失败且有 fallback：
  │       │   └─ 递归解析 fallback 区域的 token
  │       │
  │       ├─ 若 replacement == NULL → 返回 CSS_INVALID（整个输入不可解析）
  │       │
  │       └─ 追加 replacement 到输出缓冲区
  │
  └─ output = 缓冲区内容
```

**安全限制**:
- 最大递归深度: `css__var_resolve_max_depth = 100` (computed.c L87)
- 最大序列化值长度: `css__var_serialized_value_max = 64KB`

### 6.3 css__apply_resolved_property()

**入口**: `css__apply_resolved_property()` in `select/computed.c` (L940-L1030)

```
apply_resolved_property(style, property_name, resolved_value, specificity, origin)
  │
  ├─ 查找 property_name 对应的 propstrings 索引
  │
  ├─ 获取对应的 property_handlers[prop - FIRST_PROP]
  │
  ├─ tokenize resolved_value → vector
  │
  ├─ 创建临时 css_language，调用 handler(c, vector, &ctx, parsed)
  │
  ├─ 追加检查：确保解析后无多余 token
  │
  ├─ css__cascade_style_unconditional(style, parsed, specificity, origin)
  │   └─ 用 prop_specificity_map 填充 state.props[][]
  │   └─ 遍历 parsed 的每个 OPV，调用 prop_dispatch[op].cascade()
  │       └─ 内部调 css__outranks_existing() 比较 var() 声明 vs 非 var 声明
  │
  └─ css__stylesheet_style_destroy(parsed)
```

---

## 7. 计算与应用

### 7.1 颜色自定义属性的公共 API

在 `include/csseng-computed.h` (L683-L770) 中定义的公共接口：

```c
// 按名称查找自定义属性值
css_error css_computed_custom_property(style, var_name, &out_value);

// 枚举自定义属性
uint32_t    css_computed_custom_property_count(style);
css_error   css_computed_custom_property_by_index(style, index, &name, &value);

// 解析 var() 表达式（运行时可调用）
css_error   css_computed_custom_property_resolve(style, expr, &out_value);

// 枚举 var() 引用（用于调试/自省）
uint32_t    css_computed_var_ref_count(style);
css_error   css_computed_var_ref_by_index(style, index, &prop_name, &value);
css_error   css_computed_var_ref_by_property(style, property_name, &value);

// 释放线程局部解析器状态
css_error   css_computed_var_parser_cleanup(void);
```

### 7.2 绝对值计算

`css__compute_absolute_values()` 在 var() 解析之后调用，处理：
- 相对单位（em, ex, ch, rem, vw, vh, % 等）→ 绝对单位（px）
- `display` 与 `float` 的互斥修正
- 默认 border-color 值设置为 computed color

**执行顺序始终**: `resolve_var_refs` → `compute_absolute_values`
这个顺序是正确的：var() 展开可能产生相对单位值（如 `10em`），必须先展开再进行绝对值转换。

---

## 8. 两阶段完整路径对比

### 8.1 根元素路径（parent == NULL）

```
css_select_style(node=root, parent=NULL, ...)
  │
  ├─ cascade_style()              → state.props[][]
  ├─ cascade_custom_properties()  → state.computed->custom_properties[]
  ├─ cascade_var_refs()           → state.computed->var_refs[]
  ├─ 构建 prop_specificity_map    → state.computed->prop_specificity_map[]
  ├─ 伪元素 set_initial()
  │
  └─ if (parent == NULL) ← 命中
       │
       ├─ css__computed_style_resolve_var_refs(&styles[j])  ← ★ 变量解析
       │   └─ css__resolve_var_refs_atomic()
       │        ├─ clone → candidate
       │        ├─ 逐个 var_ref: resolve → apply → cascade_unconditional
       │        └─ destroy src, *style = candidate
       │
       └─ css__compute_absolute_values(NULL, ...)  ← 绝对值计算
  │
  ├─ arena_intern_style()  → 结果完全解析
  └─ 直接可用
```

### 8.2 非根元素路径（parent != NULL）

```
Stage 1: css_select_style(node=child, parent=..., ...)
          │
          ├─ cascade_style()              → 同根元素
          ├─ cascade_custom_properties()  → 同根元素
          ├─ cascade_var_refs()           → 同根元素
          ├─ 构建 prop_specificity_map    → 同根元素
          ├─ 伪元素 set_initial()
          │
          ├─ if (parent == NULL) ← 跳过
          │
          └─ arena_intern_style()  → 保存含未解析 var_refs 的部分样式

Stage 2: css_computed_style_compose(parent_style, child_style, cb, pw, &result)
          │
          ├─ 逐属性 compose → 继承父元素
          ├─ 合并 custom_properties（父→子覆盖，priority 置0）
          ├─ 复制 child 的 var_refs + prop_specificity_map → composed
          │
          ├─ css__resolve_var_refs_atomic(&composed)  ← ★★ var() 解析
          │   └─ 同根元素逻辑
          │
          └─ css__compute_absolute_values(parent, ...)  ← 绝对值计算
```

### 8.3 数据维护对比表

| 数据结构 | 级联阶段 | 根元素解析 | 非根 compose | 是否一致 |
|---|---|---|---|---|
| custom_properties | ✅ 正确保存 specificity/origin/important | ✅ | ⚠️ 全部置 0 | 不一致，但当前无影响 |
| var_refs | ✅ 正确保存 specificity/origin/important | ✅ | ✅ 完整复制 | 一致 |
| prop_specificity_map | ✅ 在 parent==NULL 前构建 | ✅ | ✅ 完整复制 | 一致 |

---

## 9. 现有问题与修复方案

### 9.1 🔴 问题一：Pseudo 元素缺少 prop_specificity_map

**问题描述**:
`prop_specificity_map` 仅在 `css_select_style()` 中为基础元素（`CSS_PSEUDO_ELEMENT_NONE`）构建。伪元素（`::before`, `::after`, `::first-line` 等）的 computed style 没有 `prop_specificity_map`。

**影响**:
在 var() 解析时，`css__cascade_style_unconditional()` 中 `state.props[][]` 全为 0，说明"非 var 声明从未设置过该属性"，导致 var() 的解析值**总是无条件胜出**。例如：

```css
.foo::before {
    color: red !important;  /* 非 var 声明 */
    content: var(--x);      /* var() 引用 */
}
/* var(--x) 展开后的 color 会覆盖 red !important，因为伪元素没有 map 记录 color 的优先级 */
```

**修复方案**:

修改 `select/select.c` 中 `css_select_style()` 函数，将 prop_specificity_map 的构建从"仅为 `CSS_PSEUDO_ELEMENT_NONE`"改为"为所有存在的伪元素构建"。

```c
// 当前代码 (L1591):
/* Build a sparse prop_specificity_map for the main element. */
css_computed_style *s = state.results->styles[CSS_PSEUDO_ELEMENT_NONE];

// 改为：为所有存在的伪元素构建
for (j = CSS_PSEUDO_ELEMENT_NONE; j < CSS_PSEUDO_ELEMENT_COUNT; j++) {
    css_computed_style *s = state.results->styles[j];
    if (s == NULL) continue;
    if (s->var_ref_count == 0) continue;
    // ... 构建 prop_specificity_map ...
}
```

**涉及文件**: `select/select.c`

---

### 9.2 🔴 问题二：`css__computed_style_clone()` 遗漏 var_ref 优先级字段

**问题描述**:
`css__computed_style_clone()` in `select/computed.c` (L797-L811) 复制 var_refs 时遗漏了 `specificity`, `important`, `origin` 三个字段。

```c
// 当前代码：
out_refs[i].property_name  = lwc_string_ref(...);
out_refs[i].value          = lwc_string_ref(...);
out_refs[i].property_index = ...;
// 缺失：
// out_refs[i].specificity = src->var_refs[i].specificity;
// out_refs[i].important   = src->var_refs[i].important;
// out_refs[i].origin      = src->var_refs[i].origin;
```

**影响评估**: 🟡 **低** — `css__resolve_var_refs_atomic()` 中 clone 后读取的是原始 `src` 的 var_refs 字段，clone 产物仅作为备用样式，不被读取优先级字段。但 clone 产物若被 arena 共享使用会丢失信息。

**修复方案**:
```c
// 在 computed.c 的 clone 函数中补齐三个字段
out_refs[i].specificity = src->var_refs[i].specificity;
out_refs[i].important   = src->var_refs[i].important;
out_refs[i].origin      = src->var_refs[i].origin;
```

**涉及文件**: `select/computed.c`

---

### 9.3 🟡 问题三：自定义属性合成时优先级信息丢失

**问题描述**:
`css_computed_style_compose()` 中将父元素和子元素的 custom_properties 拷贝到 composed 时，`specificity/origin/important` 全部被置 0。

```c
// computed.c L1478-L1482, L1542-L1546
out[out_count].specificity = 0;
out[out_count].origin      = 0;
out[out_count].important   = 0;
```

**影响评估**: 🟢 **低** — 当前 var() 解析流程仅通过 `css__find_custom_property()` 按名称查找值，不依赖优先级字段。优先级竞争由 `prop_specificity_map` 处理。

**修复方案**:

将 compose 阶段的自定义属性拷贝改为保留原始优先级信息。对于父元素继承的变量，应标记 origin 为继承来源，以便未来的 `@property` 特性使用。

```c
// 父元素拷贝时保留：
out[out_count].specificity = p->specificity;
out[out_count].origin      = p->origin;
out[out_count].important   = p->important;

// 子元素覆盖时保留：
out[out_count].specificity = c->specificity;
out[out_count].origin      = c->origin;
out[out_count].important   = c->important;
```

但注意：对于父元素继承的变量，它的 specificity/origin 可能在子元素上下文中不适用（继承的变量不应与子元素自身声明的变量用相同的 origin 权重）。因此可能需要对继承的变量设置一个特殊的 origin 标记。

**涉及文件**: `select/computed.c`

---

### 9.4 🟡 问题四：`arena__compare_var_refs()` 不比较优先级字段

**问题描述**:
`arena.c` 中的 `arena__compare_var_refs()` (L190-L225) 只比较 `property_name` 和 `value` 字符串，不比较 `property_index`, `specificity`, `important`, `origin`。

**影响评估**: 🟡 **中** — 两个元素有相同的 `var(--x, fallback)` 表达式但来自不同 origin 或具有不同的 importance 时，arena 可能错误地认为它们的 partial style 相等而共享样式。这会导致 var() 解析阶段使用错误的优先级进行比较。

例如：
```css
/* stylesheet 1 (AUTHOR, normal) */
.foo { color: var(--x, red); }

/* stylesheet 2 (AUTHOR, !important) 或 (USER, normal) */
.bar { color: var(--x, red); }
```
Arena 看到 `property_name="color"` 和 `value="var(--x, red)"` 相同，认为 `foo` 和 `bar` 的 partial style 等同。

**修复方案**:

在 `arena__compare_var_refs()` 中增加对优先级字段的比较：
```c
static inline bool arena__compare_var_refs(...) {
    // ... 现有 name/value 比较 ...
    // 增加：
    if (a->property_index != b->property_index) return false;
    if (a->specificity != b->specificity) return false;
    if (a->important != b->important) return false;
    if (a->origin != b->origin) return false;
    // ...
}
```

**涉及文件**: `select/arena.c`

---

### 9.5 🟡 问题五：`css_outranks_var_refs()` 是死代码且有破坏性副作用

**问题描述**:
`css_outranks_var_refs()` in `select/select.c` (L3453-L3473) 在 `select.h` 中声明（L111），但**全代码库无任何地方调用它**。该函数会破坏性修改 `state->computed->var_refs[]`（unref 并移除条目），且始终返回 `true`。

**影响评估**: 🟡 **低** — 未被调用，但存在安全隐患。

**修复方案**:

方案 A：删除该函数和声明（若确认为死代码）。
方案 B：加上明确的 `UNUSED` 标记和注释说明，留待未来使用。
方案 C：若预期用于 future work，修正其逻辑并补充调用点。

**涉及文件**: `select/select.c`, `select/select.h`

---

### 9.6 🟡 问题六：`cascade_var_refs()` 的 outranks 逻辑重复

**问题描述**:
`cascade_var_refs()` 在 `select/select.c` (L3323-L3449) 中内联了一份与 `outranks_custom_property()` / `css__outranks_existing()` 几乎完全相同的优先级比较逻辑（约 30 行）。

```c
// cascade_var_refs() 内部：
if (existing_origin < state->current_origin) {
    if (existing_important == 0 || existing_origin != CSS_ORIGIN_USER) {
        outranks = true;
    }
} else if (existing_origin == state->current_origin) {
    if (existing_origin == CSS_ORIGIN_UA) {
        outranks = state->current_specificity >= existing_specificity;
    } else if (existing_important == 0 && important) {
        outranks = true;
    } else if (existing_important && important == false) {
        // 保留旧值
    } else {
        outranks = state->current_specificity >= existing_specificity;
    }
} else {
    if (state->current_origin == CSS_ORIGIN_USER && important) {
        outranks = true;
    }
}
```

这段代码与 `outranks_custom_property()` 以及 `css__outranks_existing()` 是三份微妙的重复。

**影响评估**: 🟡 **中** — 若未来修改级联优先级规则（如 CSS 规范变更），三处代码需要同步修改，容易遗漏导致不一致。

**修复方案**:

将 `outranks_custom_property()` 通用的优先级比较逻辑抽取为共享内联函数或宏，在三个地方统一调用：

```c
// 在 select.c 中提取公共函数：
static inline bool css__origin_specificity_outranks(
    uint8_t existing_origin, uint8_t existing_important, uint32_t existing_specificity,
    uint8_t new_origin,      bool    new_important,      uint32_t new_specificity);
```

**涉及文件**: `select/select.c`

---

### 9.7 🟢 特性缺失：`@property` 规则不支持

**描述**: 不支持 `@property` at-rule，因此无法声明自定义属性的类型、初始值、继承行为。

**影响**: 特性缺失（feature gap），非 bug。

**涉及文件**: `parse/language.c`, `parse/properties/` (新增), `select/computed.c`

---

### 9.8 🟢 特性缺失：`env()` 函数不支持

**描述**: 不支持 `env()` CSS 环境变量函数。

**影响**: 特性缺失，非 bug。

### 9.9 🔴 新发现：Arena 样式共享缺少 prop_specificity_map 比较

**发现时间**: 2026-07-12  
**发现场景**: bootstrap.hvml 中 btn-group 的 border-radius 显示异常

**问题描述**:
`css__arena_style_is_equal()` 函数在判断两个 computed style 是否相等时，**没有比较 `prop_specificity_map`**。同时 `css__arena_hash_style()` 的哈希计算也没有包含 `prop_specificity_count`。

**影响**:
如果两个元素具有相同的计算样式值（如相同的 .btn-outline-secondary 类，相同的 border-radius 值等），但是不同的 `prop_specificity_map`（如按钮1有 `border-top-right-radius: 0`（1024），按钮4没有此规则（1）），arena 会错误地将它们视为**同一个**样式。导致：

1. 后处理的元素（如按钮4）的样式被替换为之前元素（如按钮1）的样式
2. `prop_specificity_map` 随之被替换
3. 在 var() 解析时，读取到错误优先级的 existing_spec（如 1024 而非 1）
4. var() 的解析值被错误地抑制，导致圆角丢失

**具体表现**:
```html
<div class="btn-group btn-group-sm">
  <button class="btn btn-outline-secondary">1</button>  <!-- 样式共享入池 -->
  <button class="btn btn-outline-secondary">4</button>  <!-- 被错误共享 -->
</div>
```
- 按钮1的 `prop_specificity_map` 中 `tr=1024`（` :not(:last-child)` 规则匹配）
- 按钮4的 `prop_specificity_map` 中 `tr=1`（` :not(:last-child)` 规则不匹配）
- 但按钮4被 arena 替换为按钮1的样式，继承 `tr=1024`
- 最终：`existing_spec=1024 > var_spec=256` → var() 值被抑制 → `border-top-right-radius=0`

**修复方案**:

修改 `select/arena.c`：

1. 新增 `arena__compare_prop_specificity_map()` 比较函数
2. 在 `css__arena_hash_style()` 中增加 `prop_specificity_count` 的哈希混合
3. 在 `css__arena_style_is_equal()` 函数中添加 `prop_specificity_map` 的比较

这确保不同 `prop_specificity_map` 的样式不会被 arena 错误地共享。---

## 10. 修改计划

### 10.1 优先级定义

| 优先级 | 定义 | 目标解决版本 |
|---|---|---|
| P0 | 正确性缺陷，用户可用且会触发 | 立即修复 |
| P1 | 正确性缺陷，边缘条件可能触发 | 下一个迭代 |
| P2 | 代码质量问题，无功能性影响 | 代码重构周期 |
| P3 | 特性缺失（feature gap） | 路线图规划 |

### 10.2 修改计划（已全部修复）

| 编号 | 问题 | 优先级 | 涉及文件 | 修改内容 | 状态 |
|---|---|---|---|---|---|
| FIX-1 | Pseudo 元素缺少 prop_specificity_map | P1 | `select/select.c` | 将 map 构建从仅为 NONE 改为遍历所有伪元素 | ✅ 已修复 |
| FIX-2 | var_refs clone 遗漏优先级字段 | P2 | `select/computed.c` | 在 clone 函数中补齐 3 个字段 | ✅ 已修复 |
| FIX-3 | custom_properties 合成时优先级置 0 | P2 | `select/computed.c` | 保留 specificity/origin/important | ✅ 已修复 |
| FIX-4 | arena 不比较 var_ref 优先级 | P2 | `select/arena.c` | 增加对 4 个字段的比较 | ✅ 已修复 |
| FIX-5 | 死代码 `css_outranks_var_refs` | P2 | `select/select.c`, `select/select.h` | 替换为空函数体 + 移除声明 | ✅ 已修复 |
| FIX-6 | outranks 逻辑三重复 | P3 | `select/select.c` | 抽取 `css__origin_specificity_outranks()` 公共函数 | ✅ 已修复 |
| FIX-7 | `@property` 规则 | P3 | `parse/propstrings.h`, `parse/propstrings.c`, `parse/language.c`, `select/stylesheet.h`, `select/stylesheet.c` | 新增 CSS_RULE_PROPERTY + css_property_def + 解析 + 销毁 | ✅ 已修复 |
| FIX-8 | `env()` 函数 | P3 | `parse/propstrings.h`, `parse/propstrings.c`, `parse/language.c`, `select/computed.c` | 新增 LIBCSS_ENV 字符串 + env() 识别 + 解析 fallback | ✅ 已修复 |
| FIX-9 | Arena 样式共享遗漏 prop_specificity_map | P1 | `select/arena.c` | 新增 map 比较 + 哈希混合 | ✅ 已修复 |

### 10.3 推荐实施顺序（已全部完成）

所有 9 个问题已在 2026-07-12 一次性全部修复完成。按优先级分 4 轮：

```
迭代 1（P1 正确性修复）
  ├── FIX-1: Pseudo 元素 prop_specificity_map     ✅
  ├── FIX-9: Arena 样式共享遗漏 prop_specificity_map ✅
  └── 验证：编写测试用例验证伪元素 var() 与非 var 的优先级竞争

迭代 2（P2 数据完整性）
  ├── FIX-2: clone 补齐 var_ref 优先级字段          ✅
  ├── FIX-3: compose 保留 custom_property 优先级信息  ✅
  └── FIX-4: arena 补充 var_ref 比较               ✅

迭代 3（P2/P3 代码清理）
  ├── FIX-5: 清理死代码                             ✅
  ├── FIX-6: 抽取公共 outranks 函数                 ✅
  ├── FIX-7: @property 支持                         ✅
  └── FIX-8: env() 支持                             ✅
```

### 10.4 回归测试要点

每次修改后需验证以下场景：

1. **基础 var() 解析**：
   ```css
   :root { --c: red; }
   .foo { color: var(--c); }       → color: red
   ```

2. **var() fallback**：
   ```css
   .foo { color: var(--nonexist, blue); }  → color: blue
   ```

3. **循环引用检测**：
   ```css
   :root { --a: var(--b); --b: var(--a); }
   .foo { color: var(--a); }                → 应使用初始值（或跳过）
   ```

4. **层叠优先级**：
   ```css
   .a { --c: red; }
   .b { --c: blue; }
   .foo.a.b { color: var(--c); }  → 按 specificity 最高的 --c 值
   ```

5. **伪元素 var() 优先级**：
   ```css
   .foo::before { color: red !important; content: var(--x); }
   /* 若 --x: blue，color 应为 red（非 var 的 !important 应获胜） */
   ```

6. **继承场景**：
   ```css
   :root { --c: red; }
   .child { color: var(--c); }  → color: red（继承父元素变量）
   ```

7. **Arena 共享**：
   ```css
   .a { color: var(--x, red); }
   .b { color: var(--x, red); }
   /* 两个 partial style 在 arena 中应不共享，除非 var_ref 的优先级字段也相同 */
   ```

8. **非根元素两阶段路径**：
   - 验证 `css_select_style()` + `css_computed_style_compose()` 完整路径
   - 验证 var() 在 compose 后被正确展开

---

## 附录 A：关键函数调用图

```
css_select_style()
  ├─ select_from_sheet()
  │   └─ match_selectors_in_sheet()
  │       └─ match_selector_chain()
  │           └─ cascade_style()
  │           └─ cascade_custom_properties()
  │           └─ cascade_var_refs()
  ├─ build prop_specificity_map
  │
  └─ [parent==NULL]:
       └─ css__computed_style_resolve_var_refs()
           └─ css__resolve_var_refs_atomic()
               ├─ css__computed_style_clone()
               ├─ 循环：
               │   ├─ css__resolve_var_value()      [递归]
               │   │   └─ css__find_custom_property()
               │   └─ css__apply_resolved_property()
               │       ├─ css__tokenise_value()
               │       ├─ handler()
               │       └─ css__cascade_style_unconditional()
               │           └─ prop_dispatch[].cascade()
               │               └─ css__outranks_existing()
               └─ css_computed_style_destroy()

css_computed_style_compose()
  ├─ 逐属性 prop_dispatch[].compose()
  ├─ custom_properties 合并（父→子覆盖）
  ├─ var_refs + prop_specificity_map 复制
  ├─ css__resolve_var_refs_atomic()     [同上]
  └─ css__compute_absolute_values()
```

## 附录 B：常用 API 签名

```c
// --- 公共 API (include/csseng-computed.h) ---

// 按名称查找自定义属性值
css_error css_computed_custom_property(
    const css_computed_style *style,
    const char *var_name,         // e.g. "--my-color", NUL-terminated
    const char **out_value);      // raw value string, valid while style alive

// 枚举自定义属性
uint32_t  css_computed_custom_property_count(const css_computed_style *style);
css_error css_computed_custom_property_by_index(
    const css_computed_style *style,
    uint32_t index,
    const char **out_name,       // e.g. "--my-color"
    const char **out_value);     // e.g. "red"

// 运行时解析 var() 表达式
css_error css_computed_custom_property_resolve(
    const css_computed_style *style,
    const char *expr,            // e.g. "var(--my-color, fallback)"
    char **out_value);           // allocated, caller must free()

// 释放线程局部解析器缓存
css_error css_computed_var_parser_cleanup(void);

// 枚举 var() 引用
uint32_t  css_computed_var_ref_count(const css_computed_style *style);
css_error css_computed_var_ref_by_index(style, index, &property_name, &value);
css_error css_computed_var_ref_by_property(style, property_name, &value);

// --- 内部头文件 (select/computed.h) ---
css_error css__computed_style_resolve_var_refs(css_computed_style **style);
css_error css__computed_style_clone(const css_computed_style *src, css_computed_style **out);

# CSSEng filter API migration

The structured filter implementation intentionally replaces the former
single-value `css_computed_filter()` interface. It is an ABI-breaking change;
shared CSSEng builds therefore use SOVERSION 1.

## Enum and structure changes

`CSS_FILTER_URI` and `CSS_FILTER_NONE` have been removed. A computed filter now
uses `CSS_FILTER_SET` for either `none` (a null list) or a structured value;
`CSS_FILTER_INHERIT` remains unchanged. New public data types are
`css_filter_function_type`, `css_filter_value`, `css_filter_drop_shadow`,
`css_filter_function`, and `css_computed_filter_list`. Their discriminated
fields represent the ordered functions returned by `css_computed_filters()`.

`CSS_UNIT_NUMBER` is a new `css_unit` value for unitless scalar numbers and is
not interchangeable with `CSS_UNIT_PX`. Consumers that switch on or index by
`css_unit` must handle this new value explicitly.

Consumers must use `css_computed_filters(style)`. A null result represents
`filter: none`; otherwise the returned list preserves CSS function order. The
list and URL strings are borrowed from the computed style and must not be
modified or released by the caller.

For example, a former single-URL consumer migrates as follows:

```c
/* Old API (removed): lwc_string *url; css_computed_filter(style, &url); */
const css_computed_filter_list *filters = css_computed_filters(style);
lwc_string *url = filters != NULL && filters->count == 1 &&
        filters->items[0].type == CSS_FILTER_FUNCTION_URL ?
        filters->items[0].data.url : NULL;
```

`filters` and `url` remain valid only while `style` is alive. They are borrowed
and callers must neither modify them nor call `lwc_string_unref(url)`.
On fully composed styles, a null list is `none`. Code that examines an
intermediate cascade style can call `css_computed_filter_type(style)` to
distinguish an unresolved `CSS_FILTER_INHERIT` from `CSS_FILTER_SET`. That
type query also returns `CSS_FILTER_INHERIT` when passed a null style.

For scalar filter functions, a unitless number is stored unchanged with
`CSS_UNIT_NUMBER`; it does not mean physical pixels.
Percentages retain the numeric value written in CSS: `80%` is stored as
`FIX(80)`, so consumers divide it by 100 when a normalized factor is needed.
Lengths and angles use their corresponding physical units.

`CSS_UNIT_CALC` stores an index instead of a scalar; resolve it with
`css_computed_style_get_calc(style, (uint32_t)value)` and evaluate the returned
tree using the consumer's used-value context.

`brightness()`, `contrast()`, and `saturate()` accept non-negative unitless
numbers without an upper bound. `grayscale()`, `invert()`, `opacity()`, and
`sepia()` accept numbers or percentages that are clamped to
`[0, 1]` or `[0%, 100%]`. `blur()`
requires a length (apart from unitless zero), and `hue-rotate()` requires an
angle (apart from unitless zero). Because `calc()` depends on the used-value
context, consumers evaluate it first and then apply the same non-negative and
upper-bound clamps.

A URL filter is accepted only as a single-item value. A URL cannot be mixed
with filter functions or another URL; those declarations are invalid rather
than silently producing an unsupported computed list.

For `drop-shadow()`, each of `offset_x`, `offset_y`, and `blur_radius` follows
the scalar-or-calc-index rule above. An omitted color means `currentColor`:
when `color_is_current_color` is true, the stored `color` is not meaningful
and the consumer must resolve the style's current color at used-value time.

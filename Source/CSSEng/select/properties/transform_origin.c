#include <stdlib.h>
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_calc_node *css__calc_deep_copy(css_calc_node *expr);

static css_error origin_copy_calc(const css_computed_style *src,
        css_computed_style *dst, css_fixed *value, css_unit unit)
{
    if (unit != CSS_UNIT_CALC) return CSS_OK;
    uint32_t old = (uint32_t)*value;
    if (!src->calc_expressions || old >= src->calc_expression_count ||
            !src->calc_expressions[old]) return CSS_INVALID;
    css_calc_node *copy = css__calc_deep_copy(src->calc_expressions[old]);
    if (!copy) return CSS_NOMEM;
    uint32_t slot = dst->calc_expression_count;
    css_calc_node **p = realloc(dst->calc_expressions,
            (slot + 1) * sizeof(*p));
    if (!p) { css__calc_destroy(copy); return CSS_NOMEM; }
    dst->calc_expressions = p;
    dst->calc_expressions[slot] = copy;
    dst->calc_expression_count++;
    *value = (css_fixed)slot;
    return CSS_OK;
}

css_error css__cascade_transform_origin(uint32_t opv, css_style *style,
        css_select_state *state)
{
    uint8_t type = CSS_TRANSFORM_ORIGIN_INHERIT;
    css_fixed x = 0, y = 0;
    css_unit xu = CSS_UNIT_PCT, yu = CSS_UNIT_PCT;
    if (!isInherit(opv)) {
        type = CSS_TRANSFORM_ORIGIN_SET;
        x = *((css_fixed *)style->bytecode); advance_bytecode(style,sizeof(x));
        uint32_t u = *((uint32_t *)style->bytecode); advance_bytecode(style,sizeof(u));
        xu = css__to_css_unit(u);
        if (u == UNIT_CALC) x = css__cascade_transfer_calc(style,state,opv,x);
        y = *((css_fixed *)style->bytecode); advance_bytecode(style,sizeof(y));
        u = *((uint32_t *)style->bytecode); advance_bytecode(style,sizeof(u));
        yu = css__to_css_unit(u);
        if (u == UNIT_CALC) y = css__cascade_transfer_calc(style,state,opv,y);
    }
    if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
            isInherit(opv)))
        return set_transform_origin(state->computed,type,x,xu,y,yu);
    return CSS_OK;
}

css_error css__set_transform_origin_from_hint(const css_hint *hint,
        css_computed_style *style)
{
    (void)hint;
    return set_transform_origin(style,CSS_TRANSFORM_ORIGIN_SET,
            INTTOFIX(50),CSS_UNIT_PCT,INTTOFIX(50),CSS_UNIT_PCT);
}

css_error css__initial_transform_origin(css_select_state *state)
{
    return set_transform_origin(state->computed,CSS_TRANSFORM_ORIGIN_SET,
            INTTOFIX(50),CSS_UNIT_PCT,INTTOFIX(50),CSS_UNIT_PCT);
}

css_error css__compose_transform_origin(const css_computed_style *parent,
        const css_computed_style *child, css_computed_style *result)
{
    css_fixed x, y; css_unit xu, yu;
    uint8_t type = get_transform_origin(child,&x,&xu,&y,&yu);
    const css_computed_style *src = child;
    if (type == CSS_TRANSFORM_ORIGIN_INHERIT) {
        src = parent;
        type = get_transform_origin(parent,&x,&xu,&y,&yu);
    }
    css_error e = origin_copy_calc(src,result,&x,xu);
    if (e == CSS_OK) e = origin_copy_calc(src,result,&y,yu);
    if (e != CSS_OK) return e;
    return set_transform_origin(result,type,x,xu,y,yu);
}

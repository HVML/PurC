#include <stdlib.h>
#include <string.h>
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_calc_node *css__calc_deep_copy(css_calc_node *expr);

static uint32_t copy_calc_to_style(const css_computed_style *src,
		css_computed_style *dst, uint32_t old)
{
	if (!src->calc_expressions || old >= src->calc_expression_count ||
			!src->calc_expressions[old]) return UINT32_MAX;
	css_calc_node *copy = css__calc_deep_copy(src->calc_expressions[old]);
	if (!copy) return UINT32_MAX;
	uint32_t slot = dst->calc_expression_count;
	css_calc_node **p = realloc(dst->calc_expressions,
			(slot + 1) * sizeof(*p));
	if (!p) { css__calc_destroy(copy); return UINT32_MAX; }
	dst->calc_expressions = p;
	dst->calc_expressions[slot] = copy;
	dst->calc_expression_count++;
	return slot;
}

css_error css__cascade_transform(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint8_t type = CSS_TRANSFORM_INHERIT;
	css_transform_function *items = NULL;
	uint32_t count = 0;
	if (!isInherit(opv)) {
		if (getValue(opv) == TRANSFORM_NONE) type = CSS_TRANSFORM_NONE;
		else if (getValue(opv) == TRANSFORM_LIST) {
			type = CSS_TRANSFORM_SET;
			count = *((uint32_t *)style->bytecode);
			advance_bytecode(style, sizeof(uint32_t));
			items = calloc(count, sizeof(*items));
			if (!items) return CSS_NOMEM;
			for (uint32_t i = 0; i < count; i++) {
				items[i].type = *((uint32_t *)style->bytecode);
				advance_bytecode(style, sizeof(uint32_t));
				items[i].nargs = *((uint32_t *)style->bytecode);
				advance_bytecode(style, sizeof(uint32_t));
				if (items[i].nargs > 6) { free(items); return CSS_INVALID; }
				for (uint32_t j = 0; j < items[i].nargs; j++) {
					css_fixed value = *((css_fixed *)style->bytecode);
					advance_bytecode(style, sizeof(css_fixed));
					uint32_t unit = *((uint32_t *)style->bytecode);
					advance_bytecode(style, sizeof(uint32_t));
					items[i].args[j].unit = css__to_css_unit(unit);
					if (unit == UNIT_CALC) {
						uint32_t slot = css__cascade_transfer_calc(style, state,
								opv, value);
						if (slot == UINT32_MAX) { free(items); return CSS_NOMEM; }
						value = (css_fixed)slot;
					}
					items[i].args[j].value = value;
				}
			}
		}
	}
	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv)))
		return set_transform(state->computed, type, count, items);
	free(items);
	return CSS_OK;
}

css_error css__set_transform_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	(void)hint;
	return set_transform(style, CSS_TRANSFORM_NONE, 0, NULL);
}

css_error css__initial_transform(css_select_state *state)
{
	return set_transform(state->computed, CSS_TRANSFORM_NONE, 0, NULL);
}

css_error css__compose_transform(const css_computed_style *parent,
		const css_computed_style *child, css_computed_style *result)
{
	const css_transform_function *items;
	uint32_t count;
	uint8_t type = get_transform(child, &items, &count);
	const css_computed_style *src = child;
	if (type == CSS_TRANSFORM_INHERIT) {
		src = parent;
		type = get_transform(parent, &items, &count);
	}
	if (type != CSS_TRANSFORM_SET || !items || !count)
		return set_transform(result, type, 0, NULL);
	css_transform_function *copy = malloc(count * sizeof(*copy));
	if (!copy) return CSS_NOMEM;
	memcpy(copy, items, count * sizeof(*copy));
	for (uint32_t i = 0; i < count; i++) for (uint32_t j = 0;
			j < copy[i].nargs; j++) if (copy[i].args[j].unit == CSS_UNIT_CALC) {
		uint32_t slot = copy_calc_to_style(src, result,
				(uint32_t)copy[i].args[j].value);
		if (slot == UINT32_MAX) { free(copy); return CSS_NOMEM; }
		copy[i].args[j].value = (css_fixed)slot;
	}
	return set_transform(result, type, count, copy);
}

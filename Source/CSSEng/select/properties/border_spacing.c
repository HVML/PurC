/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *		  http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

#include <string.h>
#include "parse/language.h"   /* for css__calc_deep_copy, css__calc_destroy */

css_error css__cascade_border_spacing(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_BORDER_SPACING_INHERIT;
	css_fixed hlength = 0;
	css_fixed vlength = 0;
	uint32_t hunit = UNIT_PX;
	uint32_t vunit = UNIT_PX;

	if (isInherit(opv) == false) {
		value = CSS_BORDER_SPACING_SET;
		hlength = *((css_fixed *) style->bytecode);
		advance_bytecode(style, sizeof(hlength));
		hunit = *((uint32_t *) style->bytecode);
		advance_bytecode(style, sizeof(hunit));

		vlength = *((css_fixed *) style->bytecode);
		advance_bytecode(style, sizeof(vlength));
		vunit = *((uint32_t *) style->bytecode);
		advance_bytecode(style, sizeof(vunit));
	}

	hunit = css__to_css_unit(hunit);
	vunit = css__to_css_unit(vunit);

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		/* For calc(): reclaim old trees, then transfer_calc() copies the
		 * new trees into computed and returns the computed-local calc_index.
		 * Store this index for each operand that uses calc(). */
		css_fixed stored_hlength = hlength;
		css_fixed stored_vlength = vlength;
		
		if (hunit == CSS_UNIT_CALC) {
			/* Reclaim old H calc tree */
			{
				css_fixed old_h;
				css_unit old_hu;
				css_fixed old_v;
				css_unit old_vu;
				uint8_t old_type = get_border_spacing(state->computed,
						&old_h, &old_hu, &old_v, &old_vu);
				(void)old_type;
				if (old_hu == CSS_UNIT_CALC &&
						(uint32_t)old_h < state->computed->calc_expression_count) {
					css_calc_node *old_tree =
						state->computed->calc_expressions[(uint32_t)old_h];
					if (old_tree != NULL) {
						css__calc_destroy(old_tree);
						state->computed->calc_expressions[(uint32_t)old_h] = NULL;
					}
				}
			}
			stored_hlength = (css_fixed)css__cascade_transfer_calc(style, state, opv, hlength);
			if ((uint32_t)stored_hlength == UINT32_MAX)
				return CSS_INVALID;
		}
		if (vunit == CSS_UNIT_CALC) {
			/* Reclaim old V calc tree */
			{
				css_fixed old_h;
				css_unit old_hu;
				css_fixed old_v;
				css_unit old_vu;
				uint8_t old_type = get_border_spacing(state->computed,
						&old_h, &old_hu, &old_v, &old_vu);
				(void)old_type;
				if (old_vu == CSS_UNIT_CALC &&
						(uint32_t)old_v < state->computed->calc_expression_count) {
					css_calc_node *old_tree =
						state->computed->calc_expressions[(uint32_t)old_v];
					if (old_tree != NULL) {
						css__calc_destroy(old_tree);
						state->computed->calc_expressions[(uint32_t)old_v] = NULL;
					}
				}
			}
			stored_vlength = (css_fixed)css__cascade_transfer_calc(style, state, opv, vlength);
			if ((uint32_t)stored_vlength == UINT32_MAX)
				return CSS_INVALID;
		}
		
		return set_border_spacing(state->computed, value,
				stored_hlength, hunit, stored_vlength, vunit);
	}

	return CSS_OK;
}

css_error css__set_border_spacing_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_border_spacing(style, hint->status,
		hint->data.position.h.value, hint->data.position.h.unit,
		hint->data.position.v.value, hint->data.position.v.unit);
}

css_error css__initial_border_spacing(css_select_state *state)
{
	return set_border_spacing(state->computed, CSS_BORDER_SPACING_SET,
			0, CSS_UNIT_PX, 0, CSS_UNIT_PX);
}

css_error css__compose_border_spacing(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_fixed hlength = 0, vlength = 0;
	css_unit hunit = CSS_UNIT_PX, vunit = CSS_UNIT_PX;
	uint8_t type = CSS_BORDER_SPACING_INHERIT;
	const css_computed_style *src = NULL;

	/* Determine source: child first, then parent (mirrors compose convention) */
	if (child != NULL) {
		type = get_border_spacing(child, &hlength, &hunit,
				&vlength, &vunit);
		if (type != CSS_BORDER_SPACING_INHERIT) {
			src = child;
		}
	}
	if (src == NULL && parent != NULL) {
		type = get_border_spacing(parent, &hlength, &hunit,
				&vlength, &vunit);
		if (type != CSS_BORDER_SPACING_INHERIT) {
			src = parent;
		}
	}

	/* Remap calc() expression trees from source into result.
	 * The compose callback copies the scalar (type, length, unit) from
	 * the source style, but calc_index values in the length field are
	 * only valid in the source's calc_expressions array. Deep-copy the
	 * trees into result's calc_expressions and update the indices here
	 * so that result is self-contained (no dependency on source trees). */
	if (src != NULL) {
		/* Helper lambda-like block: remap a single calc operand */
		#define REMAP_BS_CALC(val, unit_val) \
			do { \
				if (unit_val == CSS_UNIT_CALC) { \
					uint32_t old_idx = (uint32_t)(val); \
					if (old_idx < src->calc_expression_count && \
							src->calc_expressions[old_idx] != NULL) { \
						css_calc_node *copy = css__calc_deep_copy( \
								src->calc_expressions[old_idx]); \
						if (copy != NULL) { \
							uint32_t slot = result->calc_expression_count; \
							uint32_t new_count = slot + 1; \
							css_calc_node **new_arr = realloc( \
									result->calc_expressions, \
									new_count * sizeof(css_calc_node *)); \
							if (new_arr != NULL) { \
								result->calc_expressions = new_arr; \
								result->calc_expression_count = new_count; \
								new_arr[slot] = NULL; \
								result->calc_expressions[slot] = copy; \
								(val) = (css_fixed)slot; \
							} else { \
								css__calc_destroy(copy); \
							} \
						} \
					} \
				} \
			} while(0)

		REMAP_BS_CALC(hlength, hunit);
		REMAP_BS_CALC(vlength, vunit);

		#undef REMAP_BS_CALC
	}

	return set_border_spacing(result, type,
			hlength, hunit, vlength, vunit);
}

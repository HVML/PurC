/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error set_row_gap(css_computed_style *style, uint8_t type, css_fixed length, css_unit unit);
uint8_t get_row_gap(const css_computed_style *style, css_fixed *length, css_unit *unit);

css_error css__cascade_row_gap(uint32_t opv, css_style *style,
		css_select_state *state)
{
	return css__cascade_length_normal(opv, style, state, set_row_gap);
}

css_error css__set_row_gap_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_row_gap(style, hint->status,
			hint->data.length.value, hint->data.length.unit);
}

css_error css__initial_row_gap(css_select_state *state)
{
	return set_row_gap(state->computed, CSS_ROW_GAP_NORMAL,
			0, CSS_UNIT_PX);
}

css_error css__compose_row_gap(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_fixed length = 0;
	css_unit unit = CSS_UNIT_PX;
	uint8_t type = get_row_gap(child, &length, &unit);

	if (type == CSS_ROW_GAP_INHERIT) {
		type = get_row_gap(parent, &length, &unit);
	}

	return set_row_gap(result, type, length, unit);
}

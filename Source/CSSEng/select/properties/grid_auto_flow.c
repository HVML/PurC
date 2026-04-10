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

css_error set_grid_auto_flow(css_computed_style *style, uint8_t type);
uint8_t get_grid_auto_flow(const css_computed_style *style);

css_error css__cascade_grid_auto_flow(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_GRID_AUTO_FLOW_INHERIT;

	UNUSED(style);

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case GRID_AUTO_FLOW_ROW:
			value = CSS_GRID_AUTO_FLOW_ROW;
			break;
		case GRID_AUTO_FLOW_COLUMN:
			value = CSS_GRID_AUTO_FLOW_COLUMN;
			break;
		case GRID_AUTO_FLOW_ROW_DENSE:
			value = CSS_GRID_AUTO_FLOW_ROW_DENSE;
			break;
		case GRID_AUTO_FLOW_COLUMN_DENSE:
			value = CSS_GRID_AUTO_FLOW_COLUMN_DENSE;
			break;
		}
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_grid_auto_flow(state->computed, value);
	}

	return CSS_OK;
}

css_error css__set_grid_auto_flow_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_grid_auto_flow(style, hint->status);
}

css_error css__initial_grid_auto_flow(css_select_state *state)
{
	return set_grid_auto_flow(state->computed, CSS_GRID_AUTO_FLOW_ROW);
}

css_error css__compose_grid_auto_flow(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	uint8_t type = get_grid_auto_flow(child);

	if (type == CSS_GRID_AUTO_FLOW_INHERIT) {
		type = get_grid_auto_flow(parent);
	}

	return set_grid_auto_flow(result, type);
}


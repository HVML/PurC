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

css_error set_grid_auto_columns(css_computed_style *style, uint8_t type, css_fixed length, css_unit unit);
uint8_t get_grid_auto_columns(const css_computed_style *style, css_fixed *length, css_unit *unit);

css_error css__cascade_grid_auto_columns(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_GRID_AUTO_COLUMNS_INHERIT;
	css_fixed length = 0;
	uint32_t unit = UNIT_PX;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case GRID_AUTO_COLUMNS_SET:
			value = CSS_GRID_AUTO_COLUMNS_SET;
			length = *((css_fixed *) style->bytecode);
			advance_bytecode(style, sizeof(length));
			unit = *((uint32_t *) style->bytecode);
			advance_bytecode(style, sizeof(unit));
			break;
		case GRID_AUTO_COLUMNS_AUTO:
			value = CSS_GRID_AUTO_COLUMNS_AUTO;
			break;
		}
	}

	unit = css__to_css_unit(unit);

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_grid_auto_columns(state->computed, value, length, unit);
	}

	return CSS_OK;
}

css_error css__set_grid_auto_columns_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_grid_auto_columns(style, hint->status,
			hint->data.length.value, hint->data.length.unit);
}

css_error css__initial_grid_auto_columns(css_select_state *state)
{
	return set_grid_auto_columns(state->computed,
			CSS_GRID_AUTO_COLUMNS_AUTO, 0, CSS_UNIT_PX);
}

css_error css__compose_grid_auto_columns(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_fixed length = 0;
	css_unit unit = CSS_UNIT_PX;
	uint8_t type = get_grid_auto_columns(child, &length, &unit);

	if (type == CSS_GRID_AUTO_COLUMNS_INHERIT) {
		type = get_grid_auto_columns(parent, &length, &unit);
	}

	return set_grid_auto_columns(result, type, length, unit);
}


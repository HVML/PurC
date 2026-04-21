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

css_error set_grid_area(css_computed_style *style, uint8_t type, lwc_string *name);
uint8_t get_grid_area(const css_computed_style *style, lwc_string **name);

css_error css__cascade_grid_area(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_GRID_AREA_INHERIT;
	lwc_string *name = NULL;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case GRID_AREA_AUTO:
			value = CSS_GRID_AREA_AUTO;
			break;
		case GRID_AREA_NAME:
			value = CSS_GRID_AREA_NAME;
			css__stylesheet_string_get(style->sheet, *((css_code_t *) style->bytecode), &name);
			advance_bytecode(style, sizeof(css_code_t));
			break;
		}
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_grid_area(state->computed, value, name);
	}

	return CSS_OK;
}

css_error css__set_grid_area_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_grid_area(style, hint->status, hint->data.strings ? hint->data.strings[0] : NULL);
}

css_error css__initial_grid_area(css_select_state *state)
{
	return set_grid_area(state->computed, CSS_GRID_AREA_AUTO, NULL);
}

css_error css__compose_grid_area(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_error error;
	lwc_string *name = NULL;
	uint8_t type = get_grid_area(child, &name);

	if (type == CSS_GRID_AREA_INHERIT) {
		type = get_grid_area(parent, &name);
	}

	error = set_grid_area(result, type, name);
	return error;
}


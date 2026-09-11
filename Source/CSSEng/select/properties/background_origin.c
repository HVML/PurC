/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *		  http://www.opensource.org/licenses/mit-license.php
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propget.h"
#include "select/propset.h"
#include "utils/utils.h"

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error css__cascade_background_origin(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_BACKGROUND_ORIGIN_INHERIT;

	UNUSED(style);

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BACKGROUND_ORIGIN_BORDER_BOX:
			value = CSS_BACKGROUND_ORIGIN_BORDER_BOX;
			break;
		case BACKGROUND_ORIGIN_PADDING_BOX:
			value = CSS_BACKGROUND_ORIGIN_PADDING_BOX;
			break;
		case BACKGROUND_ORIGIN_CONTENT_BOX:
			value = CSS_BACKGROUND_ORIGIN_CONTENT_BOX;
			break;
		}
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_background_origin(state->computed, value);
	}

	return CSS_OK;
}

css_error css__set_background_origin_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_background_origin(style, hint->status);
}

css_error css__initial_background_origin(css_select_state *state)
{
	return set_background_origin(state->computed,
			CSS_BACKGROUND_ORIGIN_PADDING_BOX);
}

css_error css__compose_background_origin(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	uint8_t type = get_background_origin(child);

	if (type == CSS_BACKGROUND_ORIGIN_INHERIT) {
		type = get_background_origin(parent);
	}

	return set_background_origin(result, type);
}

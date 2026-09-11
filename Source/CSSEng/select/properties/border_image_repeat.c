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

static uint8_t border_image_repeat_decode_h(uint16_t value)
{
	switch (value & 0x3) {
	case BORDER_IMAGE_REPEAT_H_REPEAT:
		return CSS_BORDER_IMAGE_REPEAT_REPEAT;
	case BORDER_IMAGE_REPEAT_H_ROUND:
		return CSS_BORDER_IMAGE_REPEAT_ROUND;
	case BORDER_IMAGE_REPEAT_H_SPACE:
		return CSS_BORDER_IMAGE_REPEAT_SPACE;
	default:
		return CSS_BORDER_IMAGE_REPEAT_STRETCH;
	}
}

static uint8_t border_image_repeat_decode_v(uint16_t value)
{
	switch (value & 0xc) {
	case BORDER_IMAGE_REPEAT_V_REPEAT:
		return CSS_BORDER_IMAGE_REPEAT_REPEAT;
	case BORDER_IMAGE_REPEAT_V_ROUND:
		return CSS_BORDER_IMAGE_REPEAT_ROUND;
	case BORDER_IMAGE_REPEAT_V_SPACE:
		return CSS_BORDER_IMAGE_REPEAT_SPACE;
	default:
		return CSS_BORDER_IMAGE_REPEAT_STRETCH;
	}
}

css_error css__cascade_border_image_repeat(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint8_t h = CSS_BORDER_IMAGE_REPEAT_STRETCH;
	uint8_t v = CSS_BORDER_IMAGE_REPEAT_STRETCH;
	uint8_t type = CSS_BORDER_IMAGE_REPEAT_INHERIT;

	UNUSED(style);

	if (isInherit(opv) == false) {
		type = CSS_BORDER_IMAGE_REPEAT_SET;
		h = border_image_repeat_decode_h(getValue(opv));
		v = border_image_repeat_decode_v(getValue(opv));
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_border_image_repeat(state->computed, type, h, v);
	}

	return CSS_OK;
}

css_error css__set_border_image_repeat_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	(void) hint;
	return set_border_image_repeat(style, CSS_BORDER_IMAGE_REPEAT_SET,
			CSS_BORDER_IMAGE_REPEAT_STRETCH,
			CSS_BORDER_IMAGE_REPEAT_STRETCH);
}

css_error css__initial_border_image_repeat(css_select_state *state)
{
	return set_border_image_repeat(state->computed,
			CSS_BORDER_IMAGE_REPEAT_SET,
			CSS_BORDER_IMAGE_REPEAT_STRETCH,
			CSS_BORDER_IMAGE_REPEAT_STRETCH);
}

css_error css__compose_border_image_repeat(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	uint8_t h = CSS_BORDER_IMAGE_REPEAT_STRETCH;
	uint8_t v = CSS_BORDER_IMAGE_REPEAT_STRETCH;
	uint8_t type = get_border_image_repeat(child, &h, &v);

	if (type == CSS_BORDER_IMAGE_REPEAT_INHERIT) {
		type = get_border_image_repeat(parent, &h, &v);
	}

	return set_border_image_repeat(result, type, h, v);
}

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

#include <string.h>

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

static void border_image_width_decode(css_style *style,
		css_computed_border_image_width_data *width)
{
	uint32_t descriptor = *((uint32_t *) style->bytecode);
	advance_bytecode(style, sizeof(descriptor));

	for (uint32_t i = 0; i < 4; i++) {
		width->values[i].type = (descriptor >> (i * 4)) & 0xf;
		width->values[i].value = *((css_fixed *) style->bytecode);
		advance_bytecode(style, sizeof(css_fixed));
	}

	for (uint32_t i = 0; i < 4; i++) {
		width->values[i].unit = css__to_css_unit(*((uint32_t *) style->bytecode));
		advance_bytecode(style, sizeof(uint32_t));
	}
}

css_error css__cascade_border_image_width(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint8_t type = CSS_BORDER_IMAGE_WIDTH_INHERIT;
	css_computed_border_image_width_data width;

	memset(&width, 0, sizeof(width));

	if (isInherit(opv) == false) {
		type = CSS_BORDER_IMAGE_WIDTH_SET;
		border_image_width_decode(style, &width);
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_border_image_width(state->computed, type, &width);
	}

	return CSS_OK;
}

css_error css__set_border_image_width_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	(void) hint;
	css_computed_border_image_width_data width;

	memset(&width, 0, sizeof(width));
	for (uint32_t i = 0; i < 4; i++) {
		width.values[i].type = CSS_BORDER_IMAGE_WIDTH_NUMBER;
		width.values[i].value = INTTOFIX(1);
		width.values[i].unit = CSS_UNIT_PX;
	}

	return set_border_image_width(style, CSS_BORDER_IMAGE_WIDTH_SET, &width);
}

css_error css__initial_border_image_width(css_select_state *state)
{
	return css__set_border_image_width_from_hint(NULL, state->computed);
}

css_error css__compose_border_image_width(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_computed_border_image_width_data width;
	uint8_t type = get_border_image_width(child, &width);

	if (type == CSS_BORDER_IMAGE_WIDTH_INHERIT) {
		type = get_border_image_width(parent, &width);
	}

	return set_border_image_width(result, type, &width);
}

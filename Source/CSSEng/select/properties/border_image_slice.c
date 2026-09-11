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

static void border_image_slice_decode(css_style *style,
		css_computed_border_image_slice_data *slice)
{
	uint32_t descriptor = *((uint32_t *) style->bytecode);
	advance_bytecode(style, sizeof(descriptor));

	slice->fill = (descriptor & (1u << 16)) != 0;

	for (uint32_t i = 0; i < 4; i++) {
		slice->values[i].type = (descriptor >> (i * 4)) & 0xf;
		slice->values[i].value = *((css_fixed *) style->bytecode);
		advance_bytecode(style, sizeof(css_fixed));
	}

	for (uint32_t i = 0; i < 4; i++) {
		slice->values[i].unit = css__to_css_unit(*((uint32_t *) style->bytecode));
		advance_bytecode(style, sizeof(uint32_t));
	}
}

css_error css__cascade_border_image_slice(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint8_t type = CSS_BORDER_IMAGE_SLICE_INHERIT;
	css_computed_border_image_slice_data slice;

	memset(&slice, 0, sizeof(slice));

	if (isInherit(opv) == false) {
		type = CSS_BORDER_IMAGE_SLICE_SET;
		border_image_slice_decode(style, &slice);
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_border_image_slice(state->computed, type, &slice);
	}

	return CSS_OK;
}

css_error css__set_border_image_slice_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	(void) hint;
	css_computed_border_image_slice_data slice;

	memset(&slice, 0, sizeof(slice));
	for (uint32_t i = 0; i < 4; i++) {
		slice.values[i].type = CSS_BORDER_IMAGE_SLICE_PERCENT;
		slice.values[i].value = INTTOFIX(100);
		slice.values[i].unit = CSS_UNIT_PCT;
	}

	return set_border_image_slice(style, CSS_BORDER_IMAGE_SLICE_SET, &slice);
}

css_error css__initial_border_image_slice(css_select_state *state)
{
	return css__set_border_image_slice_from_hint(NULL, state->computed);
}

css_error css__compose_border_image_slice(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_computed_border_image_slice_data slice;
	uint8_t type = get_border_image_slice(child, &slice);

	if (type == CSS_BORDER_IMAGE_SLICE_INHERIT) {
		type = get_border_image_slice(parent, &slice);
	}

	return set_border_image_slice(result, type, &slice);
}

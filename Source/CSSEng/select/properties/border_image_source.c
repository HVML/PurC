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

css_error css__cascade_border_image_source(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_BORDER_IMAGE_SOURCE_INHERIT;
	lwc_string *uri = NULL;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BORDER_IMAGE_SOURCE_NONE:
			value = CSS_BORDER_IMAGE_SOURCE_NONE;
			break;
		case BORDER_IMAGE_SOURCE_URI:
			value = CSS_BORDER_IMAGE_SOURCE_IMAGE;
			css__stylesheet_string_get(style->sheet,
					*((css_code_t *) style->bytecode), &uri);
			advance_bytecode(style, sizeof(css_code_t));
			break;
		}
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return set_border_image_source(state->computed, value, uri);
	}

	return CSS_OK;
}

css_error css__set_border_image_source_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	css_error error = set_border_image_source(style, hint->status,
			hint->data.string);

	if (hint->data.string != NULL) {
		lwc_string_unref(hint->data.string);
	}

	return error;
}

css_error css__initial_border_image_source(css_select_state *state)
{
	return set_border_image_source(state->computed,
			CSS_BORDER_IMAGE_SOURCE_NONE, NULL);
}

css_error css__compose_border_image_source(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	lwc_string *url;
	uint8_t type = get_border_image_source(child, &url);

	if (type == CSS_BORDER_IMAGE_SOURCE_INHERIT) {
		type = get_border_image_source(parent, &url);
	}

	return set_border_image_source(result, type, url);
}

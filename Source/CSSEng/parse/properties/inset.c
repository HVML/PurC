/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *          http://www.opensource.org/licenses/mit-license.php
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

/** Parse the inset shorthand into top, right, bottom, and left. */
css_error css__parse_inset(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	static const enum css_properties_e properties[4] = {
		CSS_PROP_TOP, CSS_PROP_RIGHT, CSS_PROP_BOTTOM, CSS_PROP_LEFT
	};
	int orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	uint16_t values[4] = { 0 };
	css_fixed lengths[4] = { 0 };
	uint32_t units[4] = { 0 };
	uint32_t count = 0;
	css_error error;
	bool match;

	if (token == NULL)
		return CSS_INVALID;

	if (is_css_inherit(c, token)) {
		for (uint32_t i = 0; i < 4; i++) {
			error = css_stylesheet_style_inherit(result, properties[i]);
			if (error != CSS_OK) {
				*ctx = orig_ctx;
				return error;
			}
		}
		parserutils_vector_iterate(vector, ctx);
		return CSS_OK;
	}

	while (count < 4) {
		int value_ctx = *ctx;

		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL || is_css_inherit(c, token))
			break;

		if (token->type == CSS_TOKEN_IDENT &&
				lwc_string_caseless_isequal(token->idata,
					c->strings[AUTO], &match) == lwc_error_ok && match) {
			values[count] = TOP_AUTO;
			parserutils_vector_iterate(vector, ctx);
			error = CSS_OK;
		} else {
			values[count] = TOP_SET;
			error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX,
					&lengths[count], &units[count], result);
			if (error == CSS_OK && (units[count] & UNIT_ANGLE ||
					units[count] & UNIT_TIME || units[count] & UNIT_FREQ))
				error = CSS_INVALID;
		}

		if (error != CSS_OK) {
			*ctx = value_ctx;
			break;
		}

		count++;
		consumeWhitespace(vector, ctx);
	}

	if (count == 0) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	static const uint8_t expansion[4][4] = {
		{ 0, 0, 0, 0 },
		{ 0, 1, 0, 1 },
		{ 0, 1, 2, 1 },
		{ 0, 1, 2, 3 }
	};

	for (uint32_t side = 0; side < 4; side++) {
		uint32_t source = expansion[count - 1][side];
		error = css__stylesheet_style_appendOPV(result, properties[side], 0,
				values[source]);
		if (error == CSS_OK && values[source] == TOP_SET)
			error = css__stylesheet_style_vappend(result, 2,
					lengths[source], units[source]);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
	}

	return CSS_OK;
}

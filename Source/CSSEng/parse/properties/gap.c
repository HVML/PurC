/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 */

#include <assert.h>
#include <string.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

static css_error css__parse_gap_internal(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result,
		enum css_properties_e row_prop, enum css_properties_e col_prop,
		uint16_t row_set, uint16_t row_normal,
		uint16_t col_set, uint16_t col_normal)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_error error;
	bool match;
	css_fixed length[2] = { 0 };
	uint32_t unit[2] = { 0 };
	uint16_t value[2] = { row_normal, col_normal };
	int num_values = 0;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[INHERIT], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);

		error = css__stylesheet_style_appendOPV(result, row_prop, FLAG_INHERIT, 0);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}

		error = css__stylesheet_style_appendOPV(result, col_prop, FLAG_INHERIT, 0);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}

		return CSS_OK;
	}

	while (num_values < 2) {
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL)
			break;

		if (token->type == CSS_TOKEN_IDENT &&
				lwc_string_caseless_isequal(token->idata,
					c->strings[NORMAL], &match) == lwc_error_ok && match) {
			value[num_values] = (num_values == 0) ? row_normal : col_normal;
			parserutils_vector_iterate(vector, ctx);
		} else {
			int value_ctx = *ctx;
			error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX,
					&length[num_values], &unit[num_values], result);
			if (error != CSS_OK) {
				*ctx = value_ctx;
				break;
			}
			if (unit[num_values] & UNIT_ANGLE ||
					unit[num_values] & UNIT_TIME ||
					unit[num_values] & UNIT_FREQ || length[num_values] < 0) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			value[num_values] = (num_values == 0) ? row_set : col_set;
		}

		num_values++;
		consumeWhitespace(vector, ctx);
	}

	if (num_values == 0) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	if (num_values == 1) {
		length[1] = length[0];
		unit[1] = unit[0];
		value[1] = (value[0] == row_normal) ? col_normal : col_set;
	}

	error = css__stylesheet_style_appendOPV(result, row_prop, 0, value[0]);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	if (value[0] == row_set) {
		error = css__stylesheet_style_vappend(result, 2, length[0], unit[0]);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
	}

	error = css__stylesheet_style_appendOPV(result, col_prop, 0, value[1]);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	if (value[1] == col_set) {
		error = css__stylesheet_style_vappend(result, 2, length[1], unit[1]);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
	}

	return CSS_OK;
}


css_error css__parse_gap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	return css__parse_gap_internal(c, vector, ctx, result,
			CSS_PROP_ROW_GAP, CSS_PROP_COLUMN_GAP,
			ROW_GAP_SET, ROW_GAP_NORMAL,
			COLUMN_GAP_SET, COLUMN_GAP_NORMAL);
}


css_error css__parse_grid_gap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	return css__parse_gap(c, vector, ctx, result);
}

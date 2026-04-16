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
	int num_lengths = 0;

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

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[NORMAL], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);

		error = css__stylesheet_style_appendOPV(result, row_prop, 0, row_normal);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		error = css__stylesheet_style_appendOPV(result, col_prop, 0, col_normal);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		return CSS_OK;
	}

	error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, &length[0], &unit[0]);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	if (unit[0] & UNIT_ANGLE || unit[0] & UNIT_TIME || unit[0] & UNIT_FREQ) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	if (length[0] < 0) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	num_lengths = 1;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL) {
		error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, &length[1], &unit[1]);
		if (error == CSS_OK) {
			if (unit[1] & UNIT_ANGLE || unit[1] & UNIT_TIME || unit[1] & UNIT_FREQ) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			if (length[1] < 0) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			num_lengths = 2;
		}
	}

	if (num_lengths == 1) {
		length[1] = length[0];
		unit[1] = unit[0];
	}

	error = css__stylesheet_style_appendOPV(result, row_prop, 0, row_set);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	error = css__stylesheet_style_vappend(result, 2, length[0], unit[0]);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = css__stylesheet_style_appendOPV(result, col_prop, 0, col_set);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	error = css__stylesheet_style_vappend(result, 2, length[1], unit[1]);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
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


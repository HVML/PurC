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

css_error css__parse_grid_area(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	bool match;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[INHERIT], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		return css_stylesheet_style_inherit(result, CSS_PROP_GRID_AREA);
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[AUTO], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		return css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_AREA, 0, GRID_AREA_AUTO);
	}

	if (token->type == CSS_TOKEN_IDENT || token->type == CSS_TOKEN_STRING) {
		lwc_string *name = NULL;
		uint32_t snumber;
		name = lwc_string_ref(token->idata);
		parserutils_vector_iterate(vector, ctx);

		css_error error = css__stylesheet_string_add(c->sheet, name, &snumber);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}

		error = css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_AREA, 0, GRID_AREA_NAME);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		error = css__stylesheet_style_append(result, snumber);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
		}
		return error;
	}

	*ctx = orig_ctx;
	return CSS_INVALID;
}

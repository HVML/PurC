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

css_error css__parse_grid_auto_flow_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int np)
{
	(void)np;
	int orig_ctx = *ctx;
	const css_token *token;
	bool match;
	bool have_dir = false;
	bool is_column = false;
	bool is_dense = false;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		parserutils_vector_iterate(vector, ctx);
		return css_stylesheet_style_inherit(result, CSS_PROP_GRID_AUTO_FLOW);
	}

	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type != CSS_TOKEN_IDENT) {
			break;
		}

		if (lwc_string_caseless_isequal(token->idata, c->strings[ROW],
				&match) == lwc_error_ok && match) {
			if (have_dir) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			have_dir = true;
			is_column = false;
			parserutils_vector_iterate(vector, ctx);
		} else if (lwc_string_caseless_isequal(token->idata, c->strings[COLUMN],
				&match) == lwc_error_ok && match) {
			if (have_dir) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			have_dir = true;
			is_column = true;
			parserutils_vector_iterate(vector, ctx);
		} else if (lwc_string_caseless_isequal(token->idata, c->strings[DENSE],
				&match) == lwc_error_ok && match) {
			if (is_dense) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			is_dense = true;
			parserutils_vector_iterate(vector, ctx);
		} else {
			break;
		}

		consumeWhitespace(vector, ctx);
	}

	uint16_t v;
	if (is_column) {
		v = is_dense ? GRID_AUTO_FLOW_COLUMN_DENSE : GRID_AUTO_FLOW_COLUMN;
	} else {
		v = is_dense ? GRID_AUTO_FLOW_ROW_DENSE : GRID_AUTO_FLOW_ROW;
	}

	return css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_AUTO_FLOW, 0, v);
}

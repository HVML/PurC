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

css_error css__parse_grid_template_areas(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error = CSS_INVALID;
	const css_token *token;
	bool match;

	token = parserutils_vector_iterate(vector, ctx);
	if ((token == NULL) ||
	    ((token->type != CSS_TOKEN_IDENT) &&
	     (token->type != CSS_TOKEN_STRING))) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	if ((token->type == CSS_TOKEN_IDENT) &&
	    (lwc_string_caseless_isequal(token->idata,
			c->strings[INHERIT],
			&match) == lwc_error_ok && match)) {
		error = css_stylesheet_style_inherit(result, CSS_PROP_GRID_TEMPLATE_AREAS);
	} else if ((token->type == CSS_TOKEN_IDENT) &&
		   (lwc_string_caseless_isequal(token->idata,
				c->strings[NONE],
				&match) == lwc_error_ok && match)) {
		error = css__stylesheet_style_appendOPV(result,
				CSS_PROP_GRID_TEMPLATE_AREAS, 0, GRID_TEMPLATE_AREAS_NONE);
	} else if (token->type == CSS_TOKEN_STRING) {
		bool first = true;

#define CSS_FIRST_APPEND(CSSVAL) (first ? \
		css__stylesheet_style_appendOPV(result, \
				CSS_PROP_GRID_TEMPLATE_AREAS, 0, (CSSVAL)) : \
		css__stylesheet_style_append(result, (CSSVAL)))

		while ((token != NULL) && (token->type == CSS_TOKEN_STRING)) {
			uint32_t snumber;

			error = css__stylesheet_string_add(c->sheet,
					lwc_string_ref(token->idata),
					&snumber);
			if (error != CSS_OK)
				break;

			error = CSS_FIRST_APPEND(GRID_TEMPLATE_AREAS_STRING);
			if (error != CSS_OK)
				break;

			error = css__stylesheet_style_append(result, snumber);
			if (error != CSS_OK)
				break;

			first = false;

			consumeWhitespace(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
			if (token == NULL || token->type != CSS_TOKEN_STRING)
				break;
			token = parserutils_vector_iterate(vector, ctx);
		}

		if (error == CSS_OK) {
			error = css__stylesheet_style_append(result, GRID_TEMPLATE_AREAS_NONE);
		}
	} else {
		error = CSS_INVALID;
	}

	if (error != CSS_OK)
		*ctx = orig_ctx;

	return error;
}

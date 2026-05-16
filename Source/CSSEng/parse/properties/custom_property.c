/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2023 Beijing FMSoft Technologies Co., Ltd.
 */

#include <assert.h>
#include <string.h>
#include <stdlib.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

/**
 * Parse CSS custom property (variable) declaration
 * 
 * Custom properties start with -- and can contain any value.
 * They are resolved at computed value time using var() function.
 */
css_error css__parse_custom_property(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	
	/* Custom property value can be anything, store as raw tokens */
	(void)c;
	(void)result;
	
	/* Skip whitespace */
	consumeWhitespace(vector, ctx);
	
	/* Check if we have at least one token */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* For now, just consume all tokens until end or !important */
	/* Full implementation would store the token sequence for later resolution */
	while (token != NULL) {
		if (token->type == CSS_TOKEN_DELIM && 
		    token->data.len == 1 && token->data.data[0] == '!') {
			break;
		}
		parserutils_vector_iterate(vector, ctx);
		token = parserutils_vector_peek(vector, *ctx);
	}
	
	/* Mark as parsed - actual storage happens in language parser */
	return CSS_OK;
}

/**
 * Parse var() function reference
 * 
 * var(--name, fallback) - resolves custom property reference
 */
css_error css__parse_var_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	lwc_string *var_name = NULL;
	
	(void)c;
	(void)result;
	
	/* Expect var( */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Check if it's var( function */
	bool is_var = false;
	lwc_string_caseless_isequal(token->idata, 
		c->strings[VAR], &is_var);
	if (!is_var) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Consume var( */
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Get variable name (should be IDENT starting with --) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_IDENT) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Store variable name for resolution */
	var_name = token->idata;
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Check for fallback value (optional) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && token->type == CSS_TOKEN_DELIM &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		/* Consume comma */
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);
		
		/* Fallback value - would be parsed and stored */
		/* For now, just consume remaining tokens until ) */
		while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
			if (token->type == CSS_TOKEN_RIGHT_PAREN) {
				break;
			}
			parserutils_vector_iterate(vector, ctx);
		}
	}
	
	/* Expect closing ) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_RIGHT_PAREN) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

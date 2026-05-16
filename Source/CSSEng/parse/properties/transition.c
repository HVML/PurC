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
 * Parse transition-property property
 * 
 * Syntax: <single-transition-property>#
 * where <single-transition-property> = none | all | <property-name>
 */
css_error css__parse_transition_property(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	
	(void)c;
	(void)result;
	
	consumeWhitespace(vector, ctx);
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Check for 'none' or 'all' keywords */
	bool is_none = false, is_all = false;
	if (token->type == CSS_TOKEN_IDENT) {
		lwc_string_caseless_isequal(token->idata, 
			c->strings[NONE], &is_none);
		lwc_string_caseless_isequal(token->idata, 
			c->strings[ALL], &is_all);
	}
	
	if (is_none || is_all) {
		parserutils_vector_iterate(vector, ctx);
		return CSS_OK;
	}
	
	/* Must be an identifier (property name) */
	if (token->type != CSS_TOKEN_IDENT) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

/**
 * Parse transition-duration property
 * 
 * Syntax: <time>#
 */
css_error css__parse_transition_duration(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	
	(void)c;
	(void)result;
	
	consumeWhitespace(vector, ctx);
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Must be a time value */
	if (token->type != CSS_TOKEN_DIMENSION) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

/**
 * Parse transition-timing-function property
 * 
 * Syntax: <easing-function>#
 */
css_error css__parse_transition_timing_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	
	(void)c;
	(void)result;
	
	consumeWhitespace(vector, ctx);
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Check for keyword or function */
	if (token->type == CSS_TOKEN_IDENT) {
		/* linear, ease, ease-in, etc. */
		parserutils_vector_iterate(vector, ctx);
	} else if (token->type == CSS_TOKEN_FUNCTION) {
		/* cubic-bezier() or steps() */
		int paren_depth = 1;
		parserutils_vector_iterate(vector, ctx);
		while (paren_depth > 0) {
			token = parserutils_vector_peek(vector, *ctx);
			if (token == NULL) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			if (token->type == CSS_TOKEN_FUNCTION) {
				paren_depth++;
			} else if (token->type == CSS_TOKEN_RIGHT_PAREN) {
				paren_depth--;
			}
			if (paren_depth > 0) {
				parserutils_vector_iterate(vector, ctx);
			}
		}
		parserutils_vector_iterate(vector, ctx);
	} else {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	return CSS_OK;
}

/**
 * Parse transition-delay property
 * 
 * Syntax: <time>#
 */
css_error css__parse_transition_delay(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	
	(void)c;
	(void)result;
	
	consumeWhitespace(vector, ctx);
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Must be a time value */
	if (token->type != CSS_TOKEN_DIMENSION) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

/**
 * Parse transition shorthand property
 * 
 * Syntax: [ <transition-property> || <transition-duration> || 
 *           <transition-timing-function> || <transition-delay> ]#
 */
css_error css__parse_transition_shorthand(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	
	(void)c;
	(void)result;
	
	/* Parse transition shorthand */
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_DELIM && 
		    token->data.len == 1 && token->data.data[0] == ',') {
			/* Multiple transitions */
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);
			continue;
		}
		
		/* Parse individual transition components */
		parserutils_vector_iterate(vector, ctx);
	}
	
	return CSS_OK;
}

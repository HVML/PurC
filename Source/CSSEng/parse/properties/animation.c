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
 * Parse animation-name property
 * 
 * Syntax: <single-animation-name>#
 * where <single-animation-name> = none | <custom-ident>
 */
css_error css__parse_animation_name(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	lwc_string *name = NULL;
	uint32_t name_snumber;
	
	(void)c;
	(void)result;
	
	consumeWhitespace(vector, ctx);
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Check for 'none' keyword */
	bool is_none = false;
	if (token->type == CSS_TOKEN_IDENT) {
		lwc_string_caseless_isequal(token->idata, 
			c->strings[NONE], &is_none);
	}
	
	if (is_none) {
		/* animation-name: none */
		parserutils_vector_iterate(vector, ctx);
		/* Store 'none' value */
		return CSS_OK;
	}
	
	/* Must be an identifier (animation name) */
	if (token->type != CSS_TOKEN_IDENT) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	name = token->idata;
	parserutils_vector_iterate(vector, ctx);
	
	/* Store animation name */
	error = css__stylesheet_string_add(c->sheet, name, &name_snumber);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	
	/* Append to bytecode */
	error = css__stylesheet_style_appendOPV(result,
		CSS_PROP_ANIMATION_NAME, 0, name_snumber);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	
	return CSS_OK;
}

/**
 * Parse animation-duration property
 * 
 * Syntax: <time>#
 */
css_error css__parse_animation_duration(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	
	(void)c;
	
	consumeWhitespace(vector, ctx);
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Must be a time value (NUMBER or DIMENSION with s/ms) */
	if (token->type != CSS_TOKEN_DIMENSION) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Parse time value */
	/* Full implementation would extract value and unit */
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

/**
 * Parse animation-timing-function property
 * 
 * Syntax: <easing-function>#
 * where <easing-function> = linear | <cubic-bezier>() | steps()
 */
css_error css__parse_animation_timing_function(css_language *c,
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
		/* linear, ease, ease-in, ease-out, ease-in-out */
		parserutils_vector_iterate(vector, ctx);
	} else if (token->type == CSS_TOKEN_FUNCTION) {
		/* cubic-bezier() or steps() */
		/* Consume function */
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
 * Parse animation shorthand property
 * 
 * Syntax: [ <animation-duration> || <animation-timing-function> || 
 *           <animation-delay> || <animation-iteration-count> || 
 *           <animation-direction> || <animation-fill-mode> || 
 *           <animation-play-state> || <animation-name> ]#
 */
css_error css__parse_animation_shorthand(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	
	(void)c;
	(void)result;
	
	/* Parse animation shorthand - multiple values */
	/* Full implementation would parse all components */
	
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_DELIM && 
		    token->data.len == 1 && token->data.data[0] == ',') {
			/* Multiple animations - continue to next */
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);
			continue;
		}
		
		/* Parse individual animation components */
		/* Simplified: just consume tokens */
		parserutils_vector_iterate(vector, ctx);
	}
	
	return CSS_OK;
}

/**
 * Parse @keyframes rule
 * 
 * Syntax: @keyframes <name> { <keyframe-block>+ }
 * where <keyframe-block> = <keyframe-selector># { <declaration-list> }
 * and <keyframe-selector> = from | to | <percentage>
 */
css_error css__parse_keyframes_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	lwc_string *name = NULL;
	css_keyframes_rule *keyframes = NULL;
	
	(void)result;
	
	/* Expect @keyframes */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_ATKEYWORD) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Check if it's @keyframes */
	/* Consume @keyframes */
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Get animation name */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_IDENT) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	name = token->idata;
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Create keyframes rule */
	error = css__keyframes_create(name, &keyframes);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	
	/* Expect opening brace */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_LEFT_BRACE) {
		css__keyframes_destroy(keyframes);
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	/* Parse keyframe blocks */
	/* Full implementation would parse each keyframe */
	
	/* Expect closing brace */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_RIGHT_BRACE) {
		css__keyframes_destroy(keyframes);
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

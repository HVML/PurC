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
 * Parse @supports condition
 * 
 * Syntax:
 *   <supports-condition> = not <supports-in-parens>
 *                        | <supports-in-parens> [ and <supports-in-parens> ]*
 *                        | <supports-in-parens> [ or <supports-in-parens> ]*
 *   <supports-in-parens> = ( <supports-condition> )
 *                        | <declaration-condition>
 *   <declaration-condition> = ( <declaration> )
 */

static css_error parse_supports_condition(const parserutils_vector *vector,
		int *ctx, css_supports_condition **result);

static void free_supports_condition(css_supports_condition *cond)
{
	if (cond == NULL) return;
	
	switch (cond->type) {
	case CSS_SUPPORTS_CONDITION_AND:
	case CSS_SUPPORTS_CONDITION_OR:
		free_supports_condition((css_supports_condition *)cond->data.binary.left);
		free_supports_condition((css_supports_condition *)cond->data.binary.right);
		break;
	case CSS_SUPPORTS_CONDITION_NOT:
		free_supports_condition((css_supports_condition *)cond->data.child);
		break;
	default:
		break;
	}
	free(cond);
}

css_error css__supports_parse_condition(const parserutils_vector *vector,
		css_supports_condition **condition)
{
	int ctx = 0;
	const css_token *token;
	
	*condition = NULL;
	
	/* Parse supports condition */
	return parse_supports_condition(vector, &ctx, condition);
}

static css_error parse_supports_in_parens(const parserutils_vector *vector,
		int *ctx, css_supports_condition **result)
{
	const css_token *token;
	
	/* Expect opening paren */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_LEFT_PAREN) {
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	/* Check if it's a nested condition or declaration */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	/* Check for 'not' keyword */
	bool is_not = false;
	if (token->type == CSS_TOKEN_IDENT) {
		lwc_string_caseless_isequal(token->idata, 
			(void *)lwc_string_create("not"), &is_not);
	}
	
	if (is_not) {
		/* NOT condition */
		parserutils_vector_iterate(vector, ctx);
		
		css_supports_condition *cond = calloc(1, sizeof(css_supports_condition));
		if (cond == NULL) return CSS_NOMEM;
		
		cond->type = CSS_SUPPORTS_CONDITION_NOT;
		
		css_error error = parse_supports_in_parens(vector, ctx, 
			(css_supports_condition **)&cond->data.child);
		if (error != CSS_OK) {
			free(cond);
			return error;
		}
		
		*result = cond;
		
		/* Expect closing paren */
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL || token->type != CSS_TOKEN_RIGHT_PAREN) {
			return CSS_INVALID;
		}
		parserutils_vector_iterate(vector, ctx);
		
		return CSS_OK;
	}
	
	/* Declaration condition: (property: value) */
	/* Parse property name */
	if (token->type != CSS_TOKEN_IDENT) {
		return CSS_INVALID;
	}
	
	/* Store property name */
	/* Skip to colon */
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_COLON) {
			parserutils_vector_iterate(vector, ctx);
			break;
		}
		parserutils_vector_iterate(vector, ctx);
	}
	
	/* Parse value */
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_RIGHT_PAREN) {
			break;
		}
		parserutils_vector_iterate(vector, ctx);
	}
	
	/* Expect closing paren */
	if (token == NULL || token->type != CSS_TOKEN_RIGHT_PAREN) {
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	/* Create declaration condition */
	css_supports_condition *cond = calloc(1, sizeof(css_supports_condition));
	if (cond == NULL) return CSS_NOMEM;
	
	cond->type = CSS_SUPPORTS_CONDITION_DECLARATION;
	*result = cond;
	
	return CSS_OK;
}

static css_error parse_supports_condition(const parserutils_vector *vector,
		int *ctx, css_supports_condition **result)
{
	css_supports_condition *left = NULL;
	css_supports_condition *right = NULL;
	const css_token *token;
	css_error error;
	
	/* Parse first condition */
	error = parse_supports_in_parens(vector, ctx, &left);
	if (error != CSS_OK) return error;
	
	*result = left;
	
	/* Check for AND/OR */
	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	
	if (token != NULL && token->type == CSS_TOKEN_IDENT) {
		bool is_and = false, is_or = false;
		lwc_string_caseless_isequal(token->idata, 
			(void *)lwc_string_create("and"), &is_and);
		lwc_string_caseless_isequal(token->idata, 
			(void *)lwc_string_create("or"), &is_or);
		
		if (is_and || is_or) {
			/* Binary condition */
			css_supports_condition *cond = calloc(1, sizeof(css_supports_condition));
			if (cond == NULL) {
				free_supports_condition(left);
				return CSS_NOMEM;
			}
			
			cond->type = is_and ? CSS_SUPPORTS_CONDITION_AND : 
			                      CSS_SUPPORTS_CONDITION_OR;
			cond->data.binary.left = left;
			
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);
			
			/* Parse right side */
			error = parse_supports_condition(vector, ctx, &right);
			if (error != CSS_OK) {
				free(cond);
				return error;
			}
			
			cond->data.binary.right = right;
			*result = cond;
		}
	}
	
	return CSS_OK;
}

void css__supports_condition_destroy(css_supports_condition *condition)
{
	free_supports_condition(condition);
}

/**
 * Parse @supports rule
 * 
 * Syntax: @supports <supports-condition> { <rule-list> }
 */
css_error css__parse_supports_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	css_supports_condition *condition = NULL;
	
	(void)c;
	(void)result;
	
	/* Expect @supports */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_ATKEYWORD) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Consume @supports */
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Parse condition */
	error = css__supports_parse_condition(vector, &condition);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	
	consumeWhitespace(vector, ctx);
	
	/* Expect opening brace */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_LEFT_BRACE) {
		css__supports_condition_destroy(condition);
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	/* Parse rule list inside @supports */
	/* Full implementation would parse nested rules */
	
	/* Expect closing brace */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_RIGHT_BRACE) {
		css__supports_condition_destroy(condition);
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

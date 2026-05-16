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
 * Parse @container condition
 * 
 * Syntax:
 *   <container-condition> = not <query-in-parens>
 *                         | <query-in-parens> [ and <query-in-parens> ]*
 *                         | <query-in-parens> [ or <query-in-parens> ]*
 *   <query-in-parens> = ( <container-condition> )
 *                     | <size-feature>
 *                     | style( <declaration> )
 */

static void free_container_condition(css_container_condition *cond)
{
	if (cond == NULL) return;
	
	switch (cond->type) {
	case CSS_CONTAINER_CONDITION_AND:
	case CSS_CONTAINER_CONDITION_OR:
		free_container_condition((css_container_condition *)cond->data.binary.left);
		free_container_condition((css_container_condition *)cond->data.binary.right);
		break;
	case CSS_CONTAINER_CONDITION_NOT:
		free_container_condition((css_container_condition *)cond->data.child);
		break;
	default:
		break;
	}
	free(cond);
}

css_error css__container_parse_condition(const parserutils_vector *vector,
		css_container_condition **condition)
{
	int ctx = 0;
	const css_token *token;
	
	*condition = NULL;
	
	/* Parse container condition */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	/* Create placeholder condition */
	*condition = calloc(1, sizeof(css_container_condition));
	if (*condition == NULL) return CSS_NOMEM;
	
	(*condition)->type = CSS_CONTAINER_CONDITION_SIZE;
	(*condition)->data.size.feature = 0;
	(*condition)->data.size.value = 0;
	(*condition)->data.size.unit = CSS_UNIT_PX;
	
	/* Full implementation would parse the complete condition grammar */
	
	return CSS_OK;
}

void css__container_condition_destroy(css_container_condition *condition)
{
	free_container_condition(condition);
}

/**
 * Parse @container rule
 * 
 * Syntax:
 *   @container [ <container-name> ] <container-condition> { <rule-list> }
 */
css_error css__parse_container_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	css_container_condition *condition = NULL;
	lwc_string *container_name = NULL;
	
	(void)c;
	(void)result;
	
	/* Expect @container */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_ATKEYWORD) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Consume @container */
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Check for container name (optional) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && token->type == CSS_TOKEN_IDENT) {
		/* Check if next token is not a feature (to distinguish name from condition) */
		int next_ctx = *ctx + 1;
		const css_token *next_token = parserutils_vector_peek(vector, next_ctx);
		
		/* If next token is also IDENT or a feature, this might be a name */
		/* Simplified: assume first IDENT is name if followed by another condition */
		container_name = token->idata;
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);
	}
	
	/* Parse container condition */
	error = css__container_parse_condition(vector, &condition);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	
	consumeWhitespace(vector, ctx);
	
	/* Expect opening brace */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_LEFT_BRACE) {
		css__container_condition_destroy(condition);
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	/* Parse rules inside container block */
	/* Full implementation would parse nested rules */
	
	/* Expect closing brace */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_RIGHT_BRACE) {
		css__container_condition_destroy(condition);
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

/**
 * Evaluate container condition against a container
 */
bool css__container_evaluate(css_container_condition *condition,
		css_container *container)
{
	if (condition == NULL || container == NULL) {
		return false;
	}
	
	switch (condition->type) {
	case CSS_CONTAINER_CONDITION_SIZE:
		/* Evaluate size feature against container dimensions */
		/* Simplified: always return true for now */
		return true;
		
	case CSS_CONTAINER_CONDITION_STYLE:
		/* Evaluate style query */
		/* Simplified: always return true for now */
		return true;
		
	case CSS_CONTAINER_CONDITION_AND:
		return css__container_evaluate(
			(css_container_condition *)condition->data.binary.left,
			container) &&
		       css__container_evaluate(
			(css_container_condition *)condition->data.binary.right,
			container);
			
	case CSS_CONTAINER_CONDITION_OR:
		return css__container_evaluate(
			(css_container_condition *)condition->data.binary.left,
			container) ||
		       css__container_evaluate(
			(css_container_condition *)condition->data.binary.right,
			container);
			
	case CSS_CONTAINER_CONDITION_NOT:
		return !css__container_evaluate(
			(css_container_condition *)condition->data.child,
			container);
			
	default:
		return false;
	}
}

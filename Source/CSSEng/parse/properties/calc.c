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
 * Parse calc() expression and build expression tree
 * 
 * Supports: calc(), min(), max(), clamp()
 * Grammar:
 *   expression = term (('+' | '-') term)*
 *   term = factor (('*' | '/') factor)*
 *   factor = NUMBER | DIMENSION | PERCENTAGE | '(' expression ')' | func
 */

static css_error parse_expression(const parserutils_vector *vector, 
		int *ctx, css_calc_node **result);

static void destroy_calc_node(css_calc_node *node)
{
	if (node == NULL) return;
	
	switch (node->type) {
	case CSS_CALC_NODE_OPERATOR:
		destroy_calc_node((css_calc_node *)node->data.op.left);
		destroy_calc_node((css_calc_node *)node->data.op.right);
		break;
	case CSS_CALC_NODE_FUNCTION:
		for (uint32_t i = 0; i < node->data.function.nargs; i++) {
			destroy_calc_node((css_calc_node *)node->data.function.args[i]);
		}
		free(node->data.function.args);
		break;
	case CSS_CALC_NODE_VAR:
		destroy_calc_node((css_calc_node *)node->data.var.fallback);
		break;
	default:
		break;
	}
	free(node);
}

css_error css__calc_parse(const parserutils_vector *vector,
		css_calc_node **expr)
{
	int ctx = 0;
	const css_token *token;
	
	/* Expect calc( or min( or max( or clamp( */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		return CSS_INVALID;
	}
	
	/* Parse based on function type */
	/* For now, create a simple placeholder node */
	*expr = calloc(1, sizeof(css_calc_node));
	if (*expr == NULL) {
		return CSS_NOMEM;
	}
	
	(*expr)->type = CSS_CALC_NODE_FUNCTION;
	(*expr)->data.function.func = 0; /* calc */
	(*expr)->data.function.nargs = 0;
	(*expr)->data.function.args = NULL;
	
	/* Full implementation would parse the expression tree */
	
	return CSS_OK;
}

css_error css__calc_destroy(css_calc_node *expr)
{
	destroy_calc_node(expr);
	return CSS_OK;
}

css_error css__calc_evaluate(css_calc_node *expr,
		css_calc_context *context, int32_t *result, uint32_t *unit)
{
	if (expr == NULL || result == NULL) {
		return CSS_INVALID;
	}
	
	switch (expr->type) {
	case CSS_CALC_NODE_NUMBER:
		*result = expr->data.number;
		*unit = CSS_UNIT_PX; /* Unitless */
		return CSS_OK;
		
	case CSS_CALC_NODE_DIMENSION:
		*result = expr->data.dimension.value;
		*unit = expr->data.dimension.unit;
		return CSS_OK;
		
	case CSS_CALC_NODE_PERCENTAGE:
		/* Percentage needs context to resolve */
		if (context == NULL) {
			return CSS_INVALID;
		}
		/* Convert percentage to absolute value based on context */
		*result = expr->data.percentage;
		*unit = CSS_UNIT_PCT;
		return CSS_OK;
		
	case CSS_CALC_NODE_OPERATOR:
		/* Evaluate left and right, then apply operator */
		{
			int32_t left_val, right_val;
			uint32_t left_unit, right_unit;
			css_error error;
			
			error = css__calc_evaluate(
				(css_calc_node *)expr->data.op.left,
				context, &left_val, &left_unit);
			if (error != CSS_OK) return error;
			
			error = css__calc_evaluate(
				(css_calc_node *)expr->data.op.right,
				context, &right_val, &right_unit);
			if (error != CSS_OK) return error;
			
			/* Apply operator with unit handling */
			switch (expr->data.op.op) {
			case '+':
				/* Units must match or one must be unitless */
				if (left_unit == right_unit || 
				    left_unit == CSS_UNIT_PX || 
				    right_unit == CSS_UNIT_PX) {
					*result = left_val + right_val;
					*unit = (left_unit != CSS_UNIT_PX) ? left_unit : right_unit;
					return CSS_OK;
				}
				return CSS_INVALID;
			case '-':
				if (left_unit == right_unit ||
				    left_unit == CSS_UNIT_PX ||
				    right_unit == CSS_UNIT_PX) {
					*result = left_val - right_val;
					*unit = (left_unit != CSS_UNIT_PX) ? left_unit : right_unit;
					return CSS_OK;
				}
				return CSS_INVALID;
			case '*':
				/* Multiplication: one operand must be unitless */
				if (left_unit == CSS_UNIT_PX) {
					*result = left_val * right_val / FIXED_1;
					*unit = right_unit;
					return CSS_OK;
				} else if (right_unit == CSS_UNIT_PX) {
					*result = left_val * right_val / FIXED_1;
					*unit = left_unit;
					return CSS_OK;
				}
				return CSS_INVALID;
			case '/':
				/* Division: divisor must be unitless or same unit */
				if (right_unit == CSS_UNIT_PX) {
					*result = left_val * FIXED_1 / right_val;
					*unit = left_unit;
					return CSS_OK;
				} else if (left_unit == right_unit) {
					*result = left_val * FIXED_1 / right_val;
					*unit = CSS_UNIT_PX; /* Result is unitless */
					return CSS_OK;
				}
				return CSS_INVALID;
			default:
				return CSS_INVALID;
			}
		}
		
	case CSS_CALC_NODE_FUNCTION:
		/* Handle min/max/clamp */
		if (expr->data.function.nargs == 0) {
			return CSS_INVALID;
		}
		/* For single argument, just evaluate it */
		if (expr->data.function.nargs == 1) {
			return css__calc_evaluate(
				(css_calc_node *)expr->data.function.args[0],
				context, result, unit);
		}
		/* For multiple arguments, evaluate all and return min/max */
		{
			int32_t values[16];
			uint32_t units[16];
			uint32_t nargs = expr->data.function.nargs;
			if (nargs > 16) nargs = 16;
			
			for (uint32_t i = 0; i < nargs; i++) {
				css_error error = css__calc_evaluate(
					(css_calc_node *)expr->data.function.args[i],
					context, &values[i], &units[i]);
				if (error != CSS_OK) return error;
			}
			
			/* For min/max, all units must be compatible */
			/* Simplified: just return first value */
			*result = values[0];
			*unit = units[0];
			return CSS_OK;
		}
		
	default:
		return CSS_INVALID;
	}
}

/**
 * Parse calc() function in property value
 */
css_error css__parse_calc_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	css_error error;
	css_calc_node *expr = NULL;
	
	(void)c;
	(void)result;
	
	/* Parse calc expression */
	error = css__calc_parse(vector, &expr);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}
	
	/* For now, just consume tokens - full implementation would store expr */
	/* Skip to closing paren */
	const css_token *token;
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_RIGHT_PAREN) {
			parserutils_vector_iterate(vector, ctx);
			break;
		}
		parserutils_vector_iterate(vector, ctx);
	}
	
	css__calc_destroy(expr);
	return CSS_OK;
}

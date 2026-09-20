/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2023 Beijing FMSoft Technologies Co., Ltd.
 */

#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"
#include "parse/language.h"

/******************************************************************************
 * Helper: convert a char token to its character value                        *
 ******************************************************************************/

static inline char token_char(const css_token *token)
{
	if (token == NULL || token->type != CSS_TOKEN_CHAR)
		return 0;
	if (token->data.len == 0 || token->data.data == NULL)
		return 0;
	return (char)token->data.data[0];
}

/******************************************************************************
 * Helper: determine if a token starts an operand                               *
 ******************************************************************************/

static inline bool token_is_operand(const css_token *token)
{
	if (token == NULL)
		return false;
	switch (token->type) {
	case CSS_TOKEN_NUMBER:
	case CSS_TOKEN_DIMENSION:
	case CSS_TOKEN_PERCENTAGE:
	case CSS_TOKEN_FUNCTION:   /* min() / max() / clamp() / calc() / var() */
		return true;
	case CSS_TOKEN_CHAR:
		return token_char(token) == '(';  /* parenthesised sub-expression */
	default:
		return false;
	}
}

/******************************************************************************
 * Helper: parse a css_token NUMBER to css_fixed (int32_t)                       *
 ******************************************************************************/

static css_error parse_token_number(const css_token *token, int32_t *value)
{
	if (token == NULL || token->type != CSS_TOKEN_NUMBER || token->data.len == 0 || token->data.data == NULL)
		return CSS_INVALID;

	/* The token data is the raw byte sequence of the number string.
	 * css_fixed is (1 << CSS_RADIX_POINT) (1 << 10 = 1024) scale.
	 * For integer values like "42", we parse as integer and scale.
	 * For decimal values like "1.5", we parse as float and scale. */
	double d = 0.0;
	bool has_dot = false;
	double frac = 0.1;
	bool negative = false;
	const uint8_t *p = token->data.data;
	const uint8_t *end = p + token->data.len;

	if (p < end && *p == '-') { negative = true; p++; }
	else if (p < end && *p == '+') { p++; }

	while (p < end) {
		if (*p == '.' && !has_dot) {
			has_dot = true;
			p++;
			continue;
		}
		if (*p < '0' || *p > '9')
			break;
		if (has_dot) {
			d += (*p - '0') * frac;
			frac *= 0.1;
		} else {
			d = d * 10.0 + (*p - '0');
		}
		p++;
	}

	if (negative) d = -d;
	*value = (int32_t)(d * (1 << CSS_RADIX_POINT));
	return CSS_OK;
}

/******************************************************************************
 * Helper: parse a css_token DIMENSION to css_fixed + unit                      *
 ******************************************************************************/

static css_error parse_token_dimension(const css_token *token,
		int32_t *value, uint32_t *unit)
{
	if (token == NULL || token->type != CSS_TOKEN_DIMENSION)
		return CSS_INVALID;

	/* Convert the dimension string to a double */
	double d = 0.0;
	bool has_dot = false;
	double frac = 0.1;
	bool negative = false;
	bool unit_section = false;
	const uint8_t *p = token->data.data;
	const uint8_t *end = p + token->data.len;

	while (p < end) {
		if (!unit_section) {
			if (*p == '-') { negative = true; p++; continue; }
			if (*p == '+') { p++; continue; }
			if (*p == '.' && !has_dot) { has_dot = true; p++; continue; }
			if (*p >= '0' && *p <= '9') {
				if (has_dot) {
					d += (*p - '0') * frac;
					frac *= 0.1;
				} else {
					d = d * 10.0 + (*p - '0');
				}
				p++;
				continue;
			}
			/* hit unit */
			unit_section = true;
		}
		/* unit section - parse unit string */
		size_t unit_len = end - p;
		if (unit_len == 0) { *unit = CSS_UNIT_PX; break; }
		if (unit_len == 1 && p[0] == 'q') *unit = CSS_UNIT_Q;
		else if (unit_len == 2 && p[0] == 'p' && p[1] == 'x') *unit = CSS_UNIT_PX;
		else if (unit_len == 2 && p[0] == 'e' && p[1] == 'm') *unit = CSS_UNIT_EM;
		else if (unit_len == 2 && p[0] == 'e' && p[1] == 'x') *unit = CSS_UNIT_EX;
		else if (unit_len == 2 && p[0] == 'c' && p[1] == 'h') *unit = CSS_UNIT_CH;
		else if (unit_len == 2 && p[0] == 'i' && p[1] == 'c') *unit = CSS_UNIT_IC;
		else if (unit_len == 2 && p[0] == 'l' && p[1] == 'h') *unit = CSS_UNIT_LH;
		else if (unit_len == 2 && p[0] == 'v' && p[1] == 'w') *unit = CSS_UNIT_VW;
		else if (unit_len == 2 && p[0] == 'v' && p[1] == 'h') *unit = CSS_UNIT_VH;
		else if (unit_len == 2 && p[0] == 'v' && p[1] == 'i') *unit = CSS_UNIT_VI;
		else if (unit_len == 2 && p[0] == 'v' && p[1] == 'b') *unit = CSS_UNIT_VB;
		else if (unit_len == 2 && p[0] == 'c' && p[1] == 'm') *unit = CSS_UNIT_CM;
		else if (unit_len == 2 && p[0] == 'm' && p[1] == 'm') *unit = CSS_UNIT_MM;
		else if (unit_len == 2 && p[0] == 'i' && p[1] == 'n') *unit = CSS_UNIT_IN;
		else if (unit_len == 2 && p[0] == 'p' && p[1] == 't') *unit = CSS_UNIT_PT;
		else if (unit_len == 2 && p[0] == 'p' && p[1] == 'c') *unit = CSS_UNIT_PC;
		else if (unit_len == 2 && p[0] == 'f' && p[1] == 'r') *unit = CSS_UNIT_FR;
		else if (unit_len == 3 && p[0] == 'd' && p[1] == 'e' && p[2] == 'g') *unit = CSS_UNIT_DEG;
		else if (unit_len == 3 && p[0] == 'r' && p[1] == 'a' && p[2] == 'd') *unit = CSS_UNIT_RAD;
		else if (unit_len == 3 && p[0] == 'r' && p[1] == 'e' && p[2] == 'm') *unit = CSS_UNIT_REM;
		else if (unit_len == 3 && p[0] == 'c' && p[1] == 'a' && p[2] == 'p') *unit = CSS_UNIT_CAP;
		else if (unit_len == 3 && p[0] == 'r' && p[1] == 'l' && p[2] == 'h') *unit = CSS_UNIT_RLH;
		else if (unit_len == 4 && p[0] == 'g' && p[1] == 'r' && p[2] == 'a' && p[3] == 'd') *unit = CSS_UNIT_GRAD;
		else if (unit_len == 4 && p[0] == 't' && p[1] == 'u' && p[2] == 'r' && p[3] == 'n') *unit = CSS_UNIT_TURN;
		else if (unit_len == 4 && p[0] == 'v' && p[1] == 'm' && p[2] == 'i' && p[3] == 'n') *unit = CSS_UNIT_VMIN;
		else if (unit_len == 4 && p[0] == 'v' && p[1] == 'm' && p[2] == 'a' && p[3] == 'x') *unit = CSS_UNIT_VMAX;
		else return CSS_INVALID;
		break;
	}

	if (negative) d = -d;
	*value = (int32_t)(d * (1 << CSS_RADIX_POINT));
	return CSS_OK;
}

/******************************************************************************
 * Helper: parse a css_token PERCENTAGE to css_fixed                             *
 ******************************************************************************/

static css_error parse_token_percentage(const css_token *token, int32_t *value)
{
	if (token == NULL || token->type != CSS_TOKEN_PERCENTAGE || token->data.len == 0 || token->data.data == NULL)
		return CSS_INVALID;

	double d = 0.0;
	const uint8_t *p = token->data.data;
	const uint8_t *end = p + token->data.len;

	while (p < end) {
		if (*p >= '0' && *p <= '9') {
			d = d * 10.0 + (*p - '0');
		} else {
			break;
		}
		p++;
	}

	*value = (int32_t)(d * (1 << CSS_RADIX_POINT));
	return CSS_OK;
}

/******************************************************************************
 * Forward declarations for recursive parsing                                 *
 ******************************************************************************/

static css_error parse_expression(const parserutils_vector *vector,
		int *ctx, css_calc_node **result);
static css_error parse_term(const parserutils_vector *vector,
		int *ctx, css_calc_node **result);

/******************************************************************************
 * Parse a var() function call inside calc()                                      *
 *                                                                                *
 * Grammar: var( <custom-property-name> [, <declaration-value> ]? )              *
 ******************************************************************************/

static css_error parse_var_function(const parserutils_vector *vector,
		int *ctx, css_calc_node **result)
{
	const css_token *token;
	css_calc_node *node;

	/* Already consumed "var(" -- the FUNCTION token.
	 * Now parse: <ident> [ ',' <fallback> ] ')' */

	node = calloc(1, sizeof(css_calc_node));
	if (node == NULL) return CSS_NOMEM;
	node->type = CSS_CALC_NODE_VAR;

	/* Parse the variable name (IDENT token) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_IDENT) {
		free(node);
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);
	node->data.var.var_name = lwc_string_ref(token->idata);

	/* Check for comma (fallback) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && token->type == CSS_TOKEN_CHAR && token_char(token) == ',') {
		parserutils_vector_iterate(vector, ctx);

		/* Parse fallback expression (until closing paren) */
		css_calc_node *fallback = NULL;
		css_error err = parse_expression(vector, ctx, &fallback);
		if (err != CSS_OK) {
			css__calc_destroy(node);
			return err;
		}
		node->data.var.fallback = fallback;
	}

	/* Expect ')' */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_CHAR || token_char(token) != ')') {
		css__calc_destroy(node);
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, ctx);

	*result = node;
	return CSS_OK;
}

/******************************************************************************
 * Helper: case-insensitive comparison of lwc_string with C literal            *
 ******************************************************************************/

static bool css__lwc_is_ci(lwc_string *s, const char *lit)
{
	size_t sl = lwc_string_length(s);
	size_t ll = strlen(lit);
	if (sl != ll) return false;
	return strncasecmp(lwc_string_data(s), lit, ll) == 0;
}

/******************************************************************************
 * Parse a function call: calc() / min() / max() / clamp() / var()              *
 ******************************************************************************/

static css_error parse_function_call(const parserutils_vector *vector,
		int *ctx, css_calc_node **result)
{
	const css_token *token;
	css_calc_node *node;

	/* Already at FUNCTION token */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION)
		return CSS_INVALID;

	/* Get function name from the token's idata (interned string) */
	lwc_string *func_name = token->idata;
	parserutils_vector_iterate(vector, ctx); /* consume FUNCTION token */

	/* Determine function type */
	uint8_t func_type;
	bool is_var = false;

	if (css__lwc_is_ci(func_name, "calc")) {
		func_type = CSS_CALC_FUNC_CALC;
	} else if (css__lwc_is_ci(func_name, "min")) {
		func_type = CSS_CALC_FUNC_MIN;
	} else if (css__lwc_is_ci(func_name, "max")) {
		func_type = CSS_CALC_FUNC_MAX;
	} else if (css__lwc_is_ci(func_name, "clamp")) {
		func_type = CSS_CALC_FUNC_CLAMP;
	} else if (css__lwc_is_ci(func_name, "var")) {
		is_var = true;
	} else {
			/* Unknown function -- skip to matching paren */
			int depth = 1;
			while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
				parserutils_vector_iterate(vector, ctx);
				if (token->type == CSS_TOKEN_CHAR) {
					if (token_char(token) == '(') depth++;
					else if (token_char(token) == ')') {
						depth--;
						if (depth == 0) break;
					}
				}
			}
			/* Return a simple number node to gracefully continue */
			node = calloc(1, sizeof(css_calc_node));
			if (node == NULL) return CSS_NOMEM;
			node->type = CSS_CALC_NODE_NUMBER;
			node->data.number = 0;
			*result = node;
		return CSS_OK;
	}

	if (is_var) {
		return parse_var_function(vector, ctx, result);
	}

	/* Parse comma-separated arguments until ')' */
	node = calloc(1, sizeof(css_calc_node));
	if (node == NULL) return CSS_NOMEM;
	node->type = CSS_CALC_NODE_FUNCTION;
	node->data.function.func = func_type;

	uint32_t arg_cap = 4;
	void **args = calloc(arg_cap, sizeof(void*));
	if (args == NULL) { free(node); return CSS_NOMEM; }

	uint32_t nargs = 0;

	/* Single argument for calc() -- parse one expression then expect ')' */
	/* Multiple args for min/max/clamp -- parse expression, then comma or ')' */

	while (1) {
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL) {
			css__calc_destroy(node);
			return CSS_INVALID;
		}

		/* Check for ')' to end */
		if (token->type == CSS_TOKEN_CHAR && token_char(token) == ')') {
			parserutils_vector_iterate(vector, ctx);
			break;
		}

		/* Skip whitespace (S tokens) */
		if (token->type == CSS_TOKEN_S) {
			parserutils_vector_iterate(vector, ctx);
			continue;
		}

		/* Parse one argument expression */
		css_calc_node *arg = NULL;
		css_error err = parse_expression(vector, ctx, &arg);
		if (err != CSS_OK) {
			css__calc_destroy(node);
			return err;
		}

		/* Grow args array if needed */
		if (nargs >= arg_cap) {
			arg_cap *= 2;
			void **tmp = realloc(args, arg_cap * sizeof(void*));
			if (tmp == NULL) {
				css__calc_destroy(node);
				return CSS_NOMEM;
			}
			args = tmp;
		}
		args[nargs++] = arg;

		/* After argument, expect ',' or ')' */
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL) {
			css__calc_destroy(node);
			return CSS_INVALID;
		}

		/* Skip whitespace */
		while (token != NULL && token->type == CSS_TOKEN_S) {
			parserutils_vector_iterate(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
		}

		if (token != NULL && token->type == CSS_TOKEN_CHAR && token_char(token) == ',') {
			parserutils_vector_iterate(vector, ctx);
			continue;
		}
		/* Otherwise expect ')' (handled at top of loop) */
	}

	node->data.function.nargs = nargs;
	node->data.function.args = args;

	*result = node;
	return CSS_OK;
}

/******************************************************************************
 * Parse a factor (atomic value or parenthesised expression)                  *
 *                                                                                *
 * factor = NUMBER | DIMENSION | PERCENTAGE | '(' expression ')' | func       *
 ******************************************************************************/

static css_error parse_factor(const parserutils_vector *vector,
		int *ctx, css_calc_node **result)
{
	const css_token *token;
	css_calc_node *node;

	/* Skip leading whitespace (e.g. the space after a "+"/"-"/"*"/"/"
	 * operator, or after the "calc(" / "(" opener). */
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
			token->type == CSS_TOKEN_S) {
		parserutils_vector_iterate(vector, ctx);
	}

	if (token == NULL)
		return CSS_INVALID;

	switch (token->type) {
	case CSS_TOKEN_NUMBER:
		{
			parserutils_vector_iterate(vector, ctx);
			node = calloc(1, sizeof(css_calc_node));
			if (node == NULL) return CSS_NOMEM;
			node->type = CSS_CALC_NODE_NUMBER;
			css_error err = parse_token_number(token, &node->data.number);
			if (err != CSS_OK) { free(node); return err; }
			*result = node;
			return CSS_OK;
		}

	case CSS_TOKEN_DIMENSION:
		{
			parserutils_vector_iterate(vector, ctx);
			node = calloc(1, sizeof(css_calc_node));
			if (node == NULL) return CSS_NOMEM;
			node->type = CSS_CALC_NODE_DIMENSION;
			css_error err = parse_token_dimension(token,
					&node->data.dimension.value,
					&node->data.dimension.unit);
			if (err != CSS_OK) { free(node); return err; }
			*result = node;
			return CSS_OK;
		}

	case CSS_TOKEN_PERCENTAGE:
		{
			parserutils_vector_iterate(vector, ctx);
			node = calloc(1, sizeof(css_calc_node));
			if (node == NULL) return CSS_NOMEM;
			node->type = CSS_CALC_NODE_PERCENTAGE;
			css_error err = parse_token_percentage(token, &node->data.percentage);
			if (err != CSS_OK) { free(node); return err; }
			*result = node;
			return CSS_OK;
		}

	case CSS_TOKEN_CHAR:
		if (token_char(token) == '(') {
			parserutils_vector_iterate(vector, ctx); /* consume '(' */
			css_error err = parse_expression(vector, ctx, result);
			if (err != CSS_OK) return err;

			/* Expect ')' */
			token = parserutils_vector_peek(vector, *ctx);
			if (token == NULL || token->type != CSS_TOKEN_CHAR || token_char(token) != ')') {
				if (*result) css__calc_destroy(*result);
				return CSS_INVALID;
			}
			parserutils_vector_iterate(vector, ctx);
			return CSS_OK;
		}
		return CSS_INVALID;

	case CSS_TOKEN_FUNCTION:
		return parse_function_call(vector, ctx, result);

	default:
		return CSS_INVALID;
	}
}

/******************************************************************************
 * Parse a term: factor (('*' | '/') factor)*                                 *
 ******************************************************************************/

static css_error parse_term(const parserutils_vector *vector,
		int *ctx, css_calc_node **result)
{
	css_error err;
	css_calc_node *left = NULL;

	err = parse_factor(vector, ctx, &left);
	if (err != CSS_OK) return err;

	while (1) {
		const css_token *token = parserutils_vector_peek(vector, *ctx);

		/* Skip whitespace before a potential "*"/"/" operator. */
		while (token != NULL && token->type == CSS_TOKEN_S) {
			parserutils_vector_iterate(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
		}

		if (token == NULL) break;

		char op = 0;
		if (token->type == CSS_TOKEN_CHAR) {
			op = token_char(token);
		}

		if (op != '*' && op != '/')
			break;

		parserutils_vector_iterate(vector, ctx); /* consume operator */

		css_calc_node *right = NULL;
		err = parse_factor(vector, ctx, &right);
		if (err != CSS_OK) { css__calc_destroy(left); return err; }

		css_calc_node *op_node = calloc(1, sizeof(css_calc_node));
		if (op_node == NULL) {
			css__calc_destroy(left);
			css__calc_destroy(right);
			return CSS_NOMEM;
		}
		op_node->type = CSS_CALC_NODE_OPERATOR;
		op_node->data.op.op = op;
		op_node->data.op.left = left;
		op_node->data.op.right = right;
		left = op_node;
	}

	*result = left;
	return CSS_OK;
}

/******************************************************************************
 * Parse an expression: term (('+' | '-') term)*                              *
 ******************************************************************************/

static css_error parse_expression(const parserutils_vector *vector,
		int *ctx, css_calc_node **result)
{
	css_error err;
	css_calc_node *left = NULL;

	/* Skip leading whitespace */
	const css_token *token;
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
			token->type == CSS_TOKEN_S) {
		parserutils_vector_iterate(vector, ctx);
	}

	err = parse_term(vector, ctx, &left);
	if (err != CSS_OK) return err;

	while (1) {
		token = parserutils_vector_peek(vector, *ctx);

		/* Skip whitespace */
		while (token != NULL && token->type == CSS_TOKEN_S) {
			parserutils_vector_iterate(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
		}

		if (token == NULL) break;

		char op = 0;
		if (token->type == CSS_TOKEN_CHAR) {
			op = token_char(token);
		}

		if (op != '+' && op != '-')
			break;

		parserutils_vector_iterate(vector, ctx); /* consume operator */

		css_calc_node *right = NULL;
		err = parse_term(vector, ctx, &right);
		if (err != CSS_OK) { css__calc_destroy(left); return err; }

		css_calc_node *op_node = calloc(1, sizeof(css_calc_node));
		if (op_node == NULL) {
			css__calc_destroy(left);
			css__calc_destroy(right);
			return CSS_NOMEM;
		}
		op_node->type = CSS_CALC_NODE_OPERATOR;
		op_node->data.op.op = op;
		op_node->data.op.left = left;
		op_node->data.op.right = right;
		left = op_node;
	}

	*result = left;
	return CSS_OK;
}

/******************************************************************************
 * Public API: destroy calc expression tree                                   *
 ******************************************************************************/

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
		if (node->data.var.var_name != NULL)
			lwc_string_unref((lwc_string *)node->data.var.var_name);
		destroy_calc_node((css_calc_node *)node->data.var.fallback);
		break;
	default:
		break;
	}
	free(node);
}

css_error css__calc_destroy(css_calc_node *expr)
{
	destroy_calc_node(expr);
	return CSS_OK;
}

/******************************************************************************
 * Public API: parse a calc() expression from a token vector                  *
 *                                                                                *
 * The vector must be positioned at the FUNCTION token for the calc.          *
 * Returns the root of the expression tree.                                   *
 ******************************************************************************/

css_error css__calc_parse(const parserutils_vector *vector,
		css_calc_node **expr)
{
	int ctx = 0;
	const css_token *token;

	/* Expect a FUNCTION token */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		return CSS_INVALID;
	}

	return parse_function_call(vector, &ctx, expr);
}

/******************************************************************************
 * Helper: deep copy a calc expression tree                                   *
 ******************************************************************************/

static css_calc_node *calc_node_deep_copy(const css_calc_node *src)
{
	if (src == NULL) return NULL;

	css_calc_node *dst = calloc(1, sizeof(css_calc_node));
	if (dst == NULL) return NULL;
	dst->type = src->type;

	switch (src->type) {
	case CSS_CALC_NODE_NUMBER:
		dst->data.number = src->data.number;
		break;
	case CSS_CALC_NODE_DIMENSION:
		dst->data.dimension.value = src->data.dimension.value;
		dst->data.dimension.unit = src->data.dimension.unit;
		break;
	case CSS_CALC_NODE_PERCENTAGE:
		dst->data.percentage = src->data.percentage;
		break;
	case CSS_CALC_NODE_OPERATOR:
		dst->data.op.op = src->data.op.op;
		dst->data.op.left = calc_node_deep_copy((css_calc_node *)src->data.op.left);
		dst->data.op.right = calc_node_deep_copy((css_calc_node *)src->data.op.right);
		if ((src->data.op.left && !dst->data.op.left) ||
		    (src->data.op.right && !dst->data.op.right)) {
			css__calc_destroy(dst);
			return NULL;
		}
		break;
	case CSS_CALC_NODE_FUNCTION:
		dst->data.function.func = src->data.function.func;
		dst->data.function.nargs = src->data.function.nargs;
		dst->data.function.args = calloc(src->data.function.nargs, sizeof(void*));
		if (dst->data.function.args == NULL) {
			free(dst);
			return NULL;
		}
		for (uint32_t i = 0; i < src->data.function.nargs; i++) {
			dst->data.function.args[i] = calc_node_deep_copy(
					(css_calc_node *)src->data.function.args[i]);
			if (src->data.function.args[i] && !dst->data.function.args[i]) {
				css__calc_destroy(dst);
				return NULL;
			}
		}
		break;
	case CSS_CALC_NODE_VAR:
		dst->data.var.var_name = lwc_string_ref(
				(lwc_string *)src->data.var.var_name);
		dst->data.var.fallback = calc_node_deep_copy(
				(css_calc_node *)src->data.var.fallback);
		if (src->data.var.fallback && !dst->data.var.fallback) {
			css__calc_destroy(dst);
			return NULL;
		}
		break;
	}

	return dst;
}

css_calc_node *css__calc_deep_copy(css_calc_node *expr)
{
	return calc_node_deep_copy(expr);
}

/******************************************************************************
 * Helper: compare two calc expression trees for equality                     *
 ******************************************************************************/

static bool calc_node_is_equal(const css_calc_node *a, const css_calc_node *b)
{
	if (a == NULL && b == NULL) return true;
	if (a == NULL || b == NULL) return false;
	if (a->type != b->type) return false;

	switch (a->type) {
	case CSS_CALC_NODE_NUMBER:
		return a->data.number == b->data.number;
	case CSS_CALC_NODE_DIMENSION:
		return a->data.dimension.value == b->data.dimension.value &&
		       a->data.dimension.unit == b->data.dimension.unit;
	case CSS_CALC_NODE_PERCENTAGE:
		return a->data.percentage == b->data.percentage;
	case CSS_CALC_NODE_OPERATOR:
		return a->data.op.op == b->data.op.op &&
		       calc_node_is_equal((css_calc_node *)a->data.op.left, (css_calc_node *)b->data.op.left) &&
		       calc_node_is_equal((css_calc_node *)a->data.op.right, (css_calc_node *)b->data.op.right);
	case CSS_CALC_NODE_FUNCTION:
		if (a->data.function.func != b->data.function.func ||
		    a->data.function.nargs != b->data.function.nargs)
			return false;
		for (uint32_t i = 0; i < a->data.function.nargs; i++) {
			if (!calc_node_is_equal((css_calc_node *)a->data.function.args[i],
			                         (css_calc_node *)b->data.function.args[i]))
				return false;
		}
		return true;
	case CSS_CALC_NODE_VAR:
		{
			bool match;
			if (lwc_string_isequal((lwc_string *)a->data.var.var_name,
					(lwc_string *)b->data.var.var_name, &match) != lwc_error_ok || !match)
				return false;
			return calc_node_is_equal((css_calc_node *)a->data.var.fallback,
			                          (css_calc_node *)b->data.var.fallback);
		}
	default:
		return false;
	}
}

bool css__calc_is_equal(css_calc_node *a, css_calc_node *b)
{
	return calc_node_is_equal(a, b);
}

/******************************************************************************
 * Helper: attempt to resolve a value with its unit to pixels using context.  *
 * Returns true if resolution succeeded (result written to *px_out).          *
 * Returns false if the unit cannot be resolved (e.g. PCT without CB).        *
 ******************************************************************************/

static bool calc_resolve_to_px(int32_t value, uint32_t unit,
		const css_calc_context *ctx, int32_t *px_out)
{
	switch (unit) {
	case CSS_UNIT_PX:
		*px_out = value;
		return true;
	case CSS_UNIT_EM:
		if (ctx == NULL) return false;
		*px_out = value * ctx->font_size;
		return true;
	case CSS_UNIT_REM:
		if (ctx == NULL) return false;
		*px_out = value * ctx->root_font_size;
		return true;
	case CSS_UNIT_EX:
		if (ctx == NULL) return false;
		/* rough: 1ex ≈ 0.5em */
		*px_out = (value * ctx->font_size) / 2;
		return true;
	case CSS_UNIT_VW:
		if (ctx == NULL) return false;
		*px_out = (int32_t)(((int64_t)value * ctx->viewport_width) / 100);
		return true;
	case CSS_UNIT_VH:
		if (ctx == NULL) return false;
		*px_out = (int32_t)(((int64_t)value * ctx->viewport_height) / 100);
		return true;
	case CSS_UNIT_VMIN:
		if (ctx == NULL) return false;
		{ int32_t v = ctx->viewport_width < ctx->viewport_height ?
				ctx->viewport_width : ctx->viewport_height;
		  *px_out = (int32_t)(((int64_t)value * v) / 100); }
		return true;
	case CSS_UNIT_VMAX:
		if (ctx == NULL) return false;
		{ int32_t v = ctx->viewport_width > ctx->viewport_height ?
				ctx->viewport_width : ctx->viewport_height;
		  *px_out = (int32_t)(((int64_t)value * v) / 100); }
		return true;
	case CSS_UNIT_VI:
		/* NOTE: logical inline dimension - defaults to vw (LTR) */
		if (ctx == NULL) return false;
		*px_out = (int32_t)(((int64_t)value * ctx->viewport_width) / 100);
		return true;
	case CSS_UNIT_VB:
		/* NOTE: logical block dimension - defaults to vh (LTR) */
		if (ctx == NULL) return false;
		*px_out = (int32_t)(((int64_t)value * ctx->viewport_height) / 100);
		return true;
	case CSS_UNIT_LH:
		if (ctx == NULL) return false;
		*px_out = value * ctx->line_height;
		return true;
	case CSS_UNIT_RLH:
		if (ctx == NULL) return false;
		/* approximate: root line-height ≈ root_font_size * 1.2 */
		*px_out = (value * ctx->root_font_size * 12) / 10;
		return true;
	case CSS_UNIT_CH:
		if (ctx == NULL) return false;
		/* rough: 1ch ≈ 0.5em (advance width of "0") */
		*px_out = (value * ctx->font_size) / 2;
		return true;
	case CSS_UNIT_IC:
		if (ctx == NULL) return false;
		/* rough: 1ic ≈ 1em (advance width of "水") */
		*px_out = value * ctx->font_size;
		return true;
	case CSS_UNIT_CAP:
		if (ctx == NULL) return false;
		/* rough: 1cap ≈ 0.7em (capital letter height) */
		*px_out = (value * ctx->font_size * 7) / 10;
		return true;
	case CSS_UNIT_PCT:
		/* Percentage resolution is dimension-dependent (width vs height).
		 * The consumer should set ctx->pct_is_height to select the
		 * appropriate containing-block dimension. Default (false)
		 * matches width-related properties. */
		if (ctx == NULL) return false;
		*px_out = (int32_t)(((int64_t)value *
				(ctx->pct_is_height ?
				 ctx->cblock_height : ctx->cblock_width)) / 100);
		return true;
	default:
		return false;
	}
}

/******************************************************************************
 * Public API: evaluate calc expression tree to absolute value                *
 ******************************************************************************/

css_error css__calc_evaluate(css_calc_node *expr,
		css_calc_context *context, int32_t *result, uint32_t *unit)
{
	if (expr == NULL || result == NULL) {
		return CSS_INVALID;
	}

	switch (expr->type) {
	case CSS_CALC_NODE_NUMBER:
		*result = expr->data.number;
		*unit = CSS_UNIT_PX; /* Unitless number in calc context is treated as px */
		return CSS_OK;

	case CSS_CALC_NODE_DIMENSION:
		*result = expr->data.dimension.value;
		*unit = expr->data.dimension.unit;
		return CSS_OK;

	case CSS_CALC_NODE_PERCENTAGE:
		/* Percentage needs context to resolve */
		*result = expr->data.percentage;
		*unit = CSS_UNIT_PCT;
		return CSS_OK;

	case CSS_CALC_NODE_VAR:
		/* var() should have been resolved during compose.
		 * If we encounter it here, it's an error. */
		if (expr->data.var.fallback != NULL) {
			return css__calc_evaluate(
				(css_calc_node *)expr->data.var.fallback,
				context, result, unit);
		}
		return CSS_INVALID;

	case CSS_CALC_NODE_OPERATOR:
		/* Evaluate left and right, then apply operator */
		{
			int32_t left_val, right_val;
			uint32_t left_unit, right_unit;
			css_error error;

			if (expr->data.op.left == NULL || expr->data.op.right == NULL) {
				return CSS_INVALID;
			}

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
				/* Same unit → simple add */
				if (left_unit == right_unit) {
					*result = left_val + right_val;
					*unit = left_unit;
					return CSS_OK;
				}
				/* Mixed units must be resolved before arithmetic.  In particular,
				 * calc(50% + 10px) is not "60%".  The previous px shortcut
				 * produced exactly that incorrect result. */
				/* Font-relative or viewport unit mixing: resolve to px via context.
				 * Handles cases like em+rem, em+vw etc. by converting to px. */
				if (context != NULL) {
					int32_t left_px, right_px;
					bool l_ok = calc_resolve_to_px(left_val, left_unit,
							context, &left_px);
					bool r_ok = calc_resolve_to_px(right_val, right_unit,
							context, &right_px);
					if (l_ok && r_ok) {
						*result = left_px + right_px;
						*unit = CSS_UNIT_PX;
						return CSS_OK;
					}
				}
				return CSS_INVALID;
			case '-':
				/* Same unit → simple subtract */
				if (left_unit == right_unit) {
					*result = left_val - right_val;
					*unit = left_unit;
					return CSS_OK;
				}
				/* Resolve mixed units before subtraction; see the '+' case. */
				/* Font-relative or viewport unit mixing: resolve to px via context */
				if (context != NULL) {
					int32_t left_px, right_px;
					bool l_ok = calc_resolve_to_px(left_val, left_unit,
							context, &left_px);
					bool r_ok = calc_resolve_to_px(right_val, right_unit,
							context, &right_px);
					if (l_ok && r_ok) {
						*result = left_px - right_px;
						*unit = CSS_UNIT_PX;
						return CSS_OK;
					}
				}
				return CSS_INVALID;
			case '*':
				/* Multiplication: one operand must be unitless */
				if (left_unit == CSS_UNIT_PX) {
					*result = (int32_t)(((int64_t)left_val * (int64_t)right_val) / (1 << CSS_RADIX_POINT));
					*unit = right_unit;
					return CSS_OK;
				} else if (right_unit == CSS_UNIT_PX) {
					*result = (int32_t)(((int64_t)left_val * (int64_t)right_val) / (1 << CSS_RADIX_POINT));
					*unit = left_unit;
					return CSS_OK;
				}
				return CSS_INVALID;
			case '/':
				/* Division: divisor must be unitless or same unit */
				if (right_unit == CSS_UNIT_PX) {
					if (right_val == 0) return CSS_INVALID;
					*result = (int32_t)(((int64_t)left_val * (1 << CSS_RADIX_POINT)) / right_val);
					*unit = left_unit;
					return CSS_OK;
				} else if (left_unit == right_unit) {
					if (right_val == 0) return CSS_INVALID;
					*result = (int32_t)(((int64_t)left_val * (1 << CSS_RADIX_POINT)) / right_val);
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

		/* For multiple arguments, evaluate all and return min/max/clamp */
		{
			uint32_t nargs = expr->data.function.nargs;
			if (nargs > 64) nargs = 64; /* safety limit */

			/* clamp() requires exactly 3 arguments - validate early */
			if (expr->data.function.func == CSS_CALC_FUNC_CLAMP &&
					nargs != 3)
				return CSS_INVALID;

			/* Allocate on stack for small nargs, heap for large */
			int32_t stack_values[64];
			uint32_t stack_units[64];
			int32_t *values = stack_values;
			uint32_t *units = stack_units;

			if (nargs > 64) {
				/* Already limited above, but just in case */
				nargs = 64;
			}

			for (uint32_t i = 0; i < nargs; i++) {
				css_error error = css__calc_evaluate(
					(css_calc_node *)expr->data.function.args[i],
					context, &values[i], &units[i]);
				if (error != CSS_OK) return error;
			}

			uint8_t func_type = expr->data.function.func;

			switch (func_type) {
			case CSS_CALC_FUNC_CALC:
				*result = values[0];
				*unit = units[0];
				return CSS_OK;

			case CSS_CALC_FUNC_MIN:
				{
					/* Try unit-aware comparison: resolve all args to px */
					int32_t resolved[64];
					bool can_resolve = true;
					for (uint32_t i = 0; i < nargs && can_resolve; i++) {
						can_resolve = calc_resolve_to_px(
								values[i], units[i],
								context, &resolved[i]);
					}
					if (can_resolve) {
						*result = values[0];
						*unit = units[0];
						for (uint32_t i = 1; i < nargs; i++) {
							if (resolved[i] < resolved[0]) {
								*result = values[i];
								*unit = units[i];
							}
						}
					} else {
						/* Fall back to raw value comparison */
						*result = values[0];
						*unit = units[0];
						for (uint32_t i = 1; i < nargs; i++) {
							if (values[i] < *result) {
								*result = values[i];
								*unit = units[i];
							}
						}
					}
				}
				return CSS_OK;

			case CSS_CALC_FUNC_MAX:
				{
					/* Try unit-aware comparison: resolve all args to px */
					int32_t resolved[64];
					bool can_resolve = true;
					for (uint32_t i = 0; i < nargs && can_resolve; i++) {
						can_resolve = calc_resolve_to_px(
								values[i], units[i],
								context, &resolved[i]);
					}
					if (can_resolve) {
						*result = values[0];
						*unit = units[0];
						for (uint32_t i = 1; i < nargs; i++) {
							if (resolved[i] > resolved[0]) {
								*result = values[i];
								*unit = units[i];
							}
						}
					} else {
						/* Fall back to raw value comparison */
						*result = values[0];
						*unit = units[0];
						for (uint32_t i = 1; i < nargs; i++) {
							if (values[i] > *result) {
								*result = values[i];
								*unit = units[i];
							}
						}
					}
				}
				return CSS_OK;

			case CSS_CALC_FUNC_CLAMP:
				/* clamp(MIN, VAL, MAX) = max(MIN, min(VAL, MAX)) */
				{
					int32_t min_val = values[0];
					uint32_t min_unit = units[0];
					int32_t val = values[1];
					uint32_t val_unit = units[1];
					int32_t max_val = values[2];
					uint32_t max_unit = units[2];

					/* Try unit-aware comparison: resolve all to px */
					int32_t min_px, val_px, max_px;
					bool l_ok = calc_resolve_to_px(
							min_val, min_unit, context, &min_px);
					bool v_ok = calc_resolve_to_px(
							val, val_unit, context, &val_px);
					bool r_ok = calc_resolve_to_px(
							max_val, max_unit, context, &max_px);

					if (l_ok && v_ok && r_ok) {
						if (val_px < min_px) {
							*result = min_val;
							*unit = min_unit;
						} else if (val_px > max_px) {
							*result = max_val;
							*unit = max_unit;
						} else {
							*result = val;
							*unit = val_unit;
						}
					} else {
						/* Fall back to raw comparison */
						if (val < min_val) {
							*result = min_val;
							*unit = min_unit;
						} else if (val > max_val) {
							*result = max_val;
							*unit = max_unit;
						} else {
							*result = val;
							*unit = val_unit;
						}
					}
				}
				return CSS_OK;

			default:
				return CSS_INVALID;
			}
		}

	default:
		return CSS_INVALID;
	}
}

/******************************************************************************
 * Public API: parse calc() in property value context                         *
 *                                                                                *
 * This is called from css__parse_unit_specifier() when a FUNCTION token is   *
 * encountered.  The resulting css_calc_node is stored via                    *
 * css__stylesheet_style_calc_append (or similar mechanism).                  *
 *                                                                                *
 * The function now parses the full expression tree and passes it back.       *
 * The caller must eventually destroy the tree.                               *
 ******************************************************************************/

css_error css__parse_calc_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_calc_node **expr_out)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_error error;

	(void) c;

	/* The caller (css__parse_unit_specifier) positions *ctx at the
	 * calc()/min()/max()/clamp() FUNCTION token after consuming any
	 * leading whitespace; skip whitespace here too for safety. */
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
			token->type == CSS_TOKEN_S) {
		parserutils_vector_iterate(vector, ctx);
	}

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	/* parse_function_call() parses the whole expression starting at the
	 * caller's position and advances *ctx past the matching ')', so the
	 * caller resumes from the correct token. Previously css__calc_parse()
	 * was used, which always restarted at vector index 0 and therefore
	 * failed whenever the value had a leading whitespace token (e.g.
	 * "width: calc(...)"), silently dropping the whole declaration. */
	error = parse_function_call(vector, ctx, expr_out);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	return CSS_OK;
}

/******************************************************************************
 * Legacy wrapper: keeps backwards compat with old code that doesn't          *
 * capture the calc tree result.                                              *
 ******************************************************************************/

css_error css__parse_calc_function_legacy(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	css_calc_node *expr = NULL;
	(void)c; (void)result;

	css_error error = css__parse_calc_function(c, vector, ctx, &expr);
	if (expr != NULL) {
		css__calc_destroy(expr);
	}
	return error;
}

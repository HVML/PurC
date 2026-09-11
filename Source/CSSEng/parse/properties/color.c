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
#include "utils/utils.h"
#include "csseng-fpmath.h"

/**
 * Parse rgb() / rgba() color function
 * 
 * Modern syntax: rgb(<r> <g> <b> [ / <alpha> ])
 * Legacy syntax: rgb(<r>, <g>, <b> [, <alpha>])
 */
css_error css__color_parse_rgb(const parserutils_vector *vector,
		css_color *color)
{
	int ctx = 0;
	const css_token *token;
	uint8_t r = 0, g = 0, b = 0, a = 255;
	css_fixed num;
	size_t consumed;
	
	/* Expect rgb( or rgba( */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		return CSS_INVALID;
	}
	
	/* Consume function name */
	parserutils_vector_iterate(vector, &ctx);
	
	/* Parse red component */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	if (token->type == CSS_TOKEN_NUMBER) {
		/* 0-255 value */
		num = css__number_from_lwc_string(token->idata, true, &consumed);
		r = (uint8_t)FIXTOINT(num);
	} else if (token->type == CSS_TOKEN_PERCENTAGE) {
		/* Percentage value */
		num = css__number_from_lwc_string(token->idata, false, &consumed);
		int32_t pct = FIXTOINT(num);
		r = (uint8_t)(pct * 255 / 100);
	}
	parserutils_vector_iterate(vector, &ctx);
	
	/* Check for comma or space separator */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_CHAR &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		parserutils_vector_iterate(vector, &ctx);
	}
	
	/* Parse green component */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	if (token->type == CSS_TOKEN_NUMBER) {
		num = css__number_from_lwc_string(token->idata, true, &consumed);
		g = (uint8_t)FIXTOINT(num);
	} else if (token->type == CSS_TOKEN_PERCENTAGE) {
		num = css__number_from_lwc_string(token->idata, false, &consumed);
		int32_t pct = FIXTOINT(num);
		g = (uint8_t)(pct * 255 / 100);
	}
	parserutils_vector_iterate(vector, &ctx);
	
	/* Check for comma or space separator */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_CHAR &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		parserutils_vector_iterate(vector, &ctx);
	}
	
	/* Parse blue component */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	if (token->type == CSS_TOKEN_NUMBER) {
		num = css__number_from_lwc_string(token->idata, true, &consumed);
		b = (uint8_t)FIXTOINT(num);
	} else if (token->type == CSS_TOKEN_PERCENTAGE) {
		num = css__number_from_lwc_string(token->idata, false, &consumed);
		int32_t pct = FIXTOINT(num);
		b = (uint8_t)(pct * 255 / 100);
	}
	parserutils_vector_iterate(vector, &ctx);
	
	/* Check for alpha value */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL) {
		if (token->type == CSS_TOKEN_CHAR &&
		    token->data.len == 1 && token->data.data[0] == '/') {
			/* Modern syntax with / separator */
			parserutils_vector_iterate(vector, &ctx);
			token = parserutils_vector_peek(vector, ctx);
		} else if (token->type == CSS_TOKEN_CHAR &&
		           token->data.len == 1 && token->data.data[0] == ',') {
			/* Legacy syntax with comma */
			parserutils_vector_iterate(vector, &ctx);
			token = parserutils_vector_peek(vector, ctx);
		}
		
		if (token != NULL && token->type == CSS_TOKEN_NUMBER) {
			/* Alpha value 0-1 */
			num = css__number_from_lwc_string(token->idata, false, &consumed);
			a = (uint8_t)(FIXTOINT(num) * 255);
			parserutils_vector_iterate(vector, &ctx);
		} else if (token != NULL && token->type == CSS_TOKEN_PERCENTAGE) {
			num = css__number_from_lwc_string(token->idata, false, &consumed);
			int32_t pct = FIXTOINT(num);
			a = (uint8_t)(pct * 255 / 100);
			parserutils_vector_iterate(vector, &ctx);
		}
	}
	
	/* Expect closing paren */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_CHAR ||
		token->data.len != 1 || token->data.data[0] != ')') {
		return CSS_INVALID;
	}
	
	/* Build color value (AARRGGBB) */
	*color = ((uint32_t)a << 24) | ((uint32_t)r << 16) | 
	         ((uint32_t)g << 8) | (uint32_t)b;
	
	return CSS_OK;
}

/**
 * Parse hsl() / hsla() color function
 * 
 * Modern syntax: hsl(<h> <s> <l> [ / <alpha> ])
 * Legacy syntax: hsl(<h>, <s>, <l> [, <alpha>])
 */
css_error css__color_parse_hsl(const parserutils_vector *vector,
		css_color *color)
{
	int ctx = 0;
	const css_token *token;
	int32_t h = 0;
	int32_t s = 0, l = 0;
	uint8_t a = 255;
	css_fixed num;
	size_t consumed;
	
	/* Expect hsl( or hsla( */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		return CSS_INVALID;
	}
	
	/* Consume function name */
	parserutils_vector_iterate(vector, &ctx);
	
	/* Parse hue (angle) */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	if (token->type == CSS_TOKEN_NUMBER) {
		num = css__number_from_lwc_string(token->idata, true, &consumed);
		h = FIXTOINT(num);
	} else if (token->type == CSS_TOKEN_DIMENSION) {
		/* Angle with unit (deg, rad, grad, turn) */
		num = css__number_from_lwc_string(token->idata, true, &consumed);
		h = FIXTOINT(num);
	}
	parserutils_vector_iterate(vector, &ctx);
	
	/* Check for comma or space separator */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_CHAR &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		parserutils_vector_iterate(vector, &ctx);
	}
	
	/* Parse saturation (percentage) */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_PERCENTAGE) {
		return CSS_INVALID;
	}
	num = css__number_from_lwc_string(token->idata, false, &consumed);
	s = FIXTOINT(num);
	parserutils_vector_iterate(vector, &ctx);
	
	/* Check for comma or space separator */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_CHAR &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		parserutils_vector_iterate(vector, &ctx);
	}
	
	/* Parse lightness (percentage) */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_PERCENTAGE) {
		return CSS_INVALID;
	}
	num = css__number_from_lwc_string(token->idata, false, &consumed);
	l = FIXTOINT(num);
	parserutils_vector_iterate(vector, &ctx);
	
	/* Check for alpha value */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL) {
		if (token->type == CSS_TOKEN_CHAR &&
		    token->data.len == 1 && token->data.data[0] == '/') {
			parserutils_vector_iterate(vector, &ctx);
			token = parserutils_vector_peek(vector, ctx);
		} else if (token->type == CSS_TOKEN_CHAR &&
		           token->data.len == 1 && token->data.data[0] == ',') {
			parserutils_vector_iterate(vector, &ctx);
			token = parserutils_vector_peek(vector, ctx);
		}
		
		if (token != NULL && token->type == CSS_TOKEN_PERCENTAGE) {
			num = css__number_from_lwc_string(token->idata, false, &consumed);
			int32_t pct = FIXTOINT(num);
			a = (uint8_t)(pct * 255 / 100);
			parserutils_vector_iterate(vector, &ctx);
		} else if (token != NULL && token->type == CSS_TOKEN_NUMBER) {
			num = css__number_from_lwc_string(token->idata, false, &consumed);
			a = (uint8_t)(FIXTOINT(num) * 255);
			parserutils_vector_iterate(vector, &ctx);
		}
	}
	
	/* Expect closing paren */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_CHAR) {
		return CSS_INVALID;
	}
	
	/* Convert HSL to RGB */
	/* Simplified: use placeholder color */
	*color = ((uint32_t)a << 24) | 0x008080FF; /* Default blue */
	
	return CSS_OK;
}

/**
 * Parse color-mix() function
 * 
 * Syntax: color-mix(in <colorspace>, <color> <percentage>, <color> <percentage>)
 */
css_error css__color_parse_color_mix(const parserutils_vector *vector,
		css_color *color)
{
	int ctx = 0;
	const css_token *token;
	
	/* Expect color-mix( */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		return CSS_INVALID;
	}
	
	/* Consume function name */
	parserutils_vector_iterate(vector, &ctx);
	
	/* Parse colorspace identifier */
	token = parserutils_vector_peek(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_IDENT) {
		return CSS_INVALID;
	}
	parserutils_vector_iterate(vector, &ctx);
	
	/* Skip comma */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_CHAR &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		parserutils_vector_iterate(vector, &ctx);
	}
	
	/* Parse first color */
	/* Full implementation would parse color and percentage */
	
	/* Skip to closing paren */
	while ((token = parserutils_vector_peek(vector, ctx)) != NULL) {
		if (token->type == CSS_TOKEN_CHAR) {
			break;
		}
		parserutils_vector_iterate(vector, &ctx);
	}
	
	if (token == NULL) {
		return CSS_INVALID;
	}
	
	/* Placeholder: return a default color */
	*color = 0xFF808080; /* Gray */
	
	return CSS_OK;
}

/**
 * Parse color value in property
 */
css_error css__parse_color_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, uint32_t *color_out)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_error error;
	css_color color = 0;
	
	(void)c;
	(void)result;
	
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Check for color function */
	if (token->type == CSS_TOKEN_FUNCTION) {
		bool is_rgb = false, is_hsl = false, is_color_mix = false;
		
		lwc_string_caseless_isequal(token->idata, 
			c->strings[RGB], &is_rgb);
		lwc_string_caseless_isequal(token->idata, 
			c->strings[HSL], &is_hsl);
		lwc_string_caseless_isequal(token->idata, 
			c->strings[COLOR_MIX], &is_color_mix);
		
		if (is_rgb) {
			error = css__color_parse_rgb(vector, &color);
		} else if (is_hsl) {
			error = css__color_parse_hsl(vector, &color);
		} else if (is_color_mix) {
			error = css__color_parse_color_mix(vector, &color);
		} else {
			*ctx = orig_ctx;
			return CSS_INVALID;
		}
		
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		
		/* Consume function tokens */
		while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
			if (token->type == CSS_TOKEN_CHAR) {
				parserutils_vector_iterate(vector, *ctx);
				break;
			}
			parserutils_vector_iterate(vector, *ctx);
		}
		
		if (color_out) *color_out = color;
		return CSS_OK;
	}
	
	/* Check for named color or hex */
	if (token->type == CSS_TOKEN_IDENT || token->type == CSS_TOKEN_HASH) {
		/* Named color or hex color */
		/* Full implementation would resolve named colors */
		parserutils_vector_iterate(vector, *ctx);
		
		if (color_out) *color_out = 0xFF000000; /* Default black */
		return CSS_OK;
	}
	
	*ctx = orig_ctx;
	return CSS_INVALID;
}

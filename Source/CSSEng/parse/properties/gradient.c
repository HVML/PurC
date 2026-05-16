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
 * Parse linear-gradient() function
 * 
 * Syntax: linear-gradient([angle | to <side-or-corner>], <color-stop>+)
 */
css_error css__gradient_parse_linear(const parserutils_vector *vector,
		css_linear_gradient **gradient)
{
	int ctx = 0;
	const css_token *token;
	
	/* Allocate gradient structure */
	*gradient = calloc(1, sizeof(css_linear_gradient));
	if (*gradient == NULL) {
		return CSS_NOMEM;
	}
	
	/* Default angle */
	(*gradient)->angle = 0;
	(*gradient)->angle_unit = CSS_UNIT_DEG;
	(*gradient)->repeating = false;
	
	/* Check for repeating- prefix */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_FUNCTION) {
		bool is_repeating = false;
		lwc_string *func_name = token->idata;
		/* Check if function name starts with "repeating-" */
		/* Simplified: assume it's linear-gradient for now */
	}
	
	/* Parse angle or direction (optional) */
	token = parserutils_vector_peek(vector, ctx);
	if (token != NULL && token->type == CSS_TOKEN_NUMBER) {
		/* Angle specified */
		(*gradient)->angle = token->idata ? 
			*((int32_t*)token->idata) : 0;
		parserutils_vector_iterate(vector, &ctx);
		
		/* Check for unit */
		token = parserutils_vector_peek(vector, ctx);
		if (token != NULL && token->type == CSS_TOKEN_DIMENSION) {
			/* Parse unit */
			(*gradient)->angle_unit = CSS_UNIT_DEG; /* Default */
		}
	}
	
	/* Parse color stops */
	/* Simplified: just allocate placeholder */
	(*gradient)->stops = NULL;
	(*gradient)->num_stops = 0;
	
	return CSS_OK;
}

/**
 * Parse radial-gradient() function
 * 
 * Syntax: radial-gradient([<shape> || <size>] [at <position>], <color-stop>+)
 */
css_error css__gradient_parse_radial(const parserutils_vector *vector,
		css_radial_gradient **gradient)
{
	int ctx = 0;
	
	/* Allocate gradient structure */
	*gradient = calloc(1, sizeof(css_radial_gradient));
	if (*gradient == NULL) {
		return CSS_NOMEM;
	}
	
	/* Defaults */
	(*gradient)->shape = 0; /* circle */
	(*gradient)->size = 0;  /* farthest-corner */
	(*gradient)->pos_x = 0;
	(*gradient)->pos_y = 0;
	(*gradient)->pos_unit = CSS_UNIT_PCT;
	(*gradient)->repeating = false;
	(*gradient)->stops = NULL;
	(*gradient)->num_stops = 0;
	
	/* Parse shape, size, position, and color stops */
	/* Full implementation would parse all parameters */
	
	return CSS_OK;
}

/**
 * Parse conic-gradient() function
 * 
 * Syntax: conic-gradient([from <angle>] [at <position>], <color-stop>+)
 */
css_error css__gradient_parse_conic(const parserutils_vector *vector,
		css_conic_gradient **gradient)
{
	int ctx = 0;
	
	/* Allocate gradient structure */
	*gradient = calloc(1, sizeof(css_conic_gradient));
	if (*gradient == NULL) {
		return CSS_NOMEM;
	}
	
	/* Defaults */
	(*gradient)->angle = 0;
	(*gradient)->angle_unit = CSS_UNIT_DEG;
	(*gradient)->pos_x = 0;
	(*gradient)->pos_y = 0;
	(*gradient)->pos_unit = CSS_UNIT_PCT;
	(*gradient)->repeating = false;
	(*gradient)->stops = NULL;
	(*gradient)->num_stops = 0;
	
	/* Parse angle, position, and color stops */
	/* Full implementation would parse all parameters */
	
	return CSS_OK;
}

void css__gradient_destroy(void *gradient)
{
	if (gradient == NULL) return;
	
	/* Determine gradient type and free appropriately */
	/* For now, just free the structure */
	free(gradient);
}

/**
 * Parse gradient in property value (e.g., background-image)
 */
css_error css__parse_gradient_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_error error;
	
	(void)c;
	(void)result;
	
	/* Expect gradient function */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Determine gradient type and parse */
	/* For now, just consume tokens until closing paren */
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
	
	/* Consume closing paren */
	parserutils_vector_iterate(vector, ctx);
	
	return CSS_OK;
}

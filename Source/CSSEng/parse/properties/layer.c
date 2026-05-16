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
 * Create a CSS layer
 */
css_error css__layer_create(lwc_string *name, css_layer **result)
{
	if (result == NULL) return CSS_INVALID;
	
	css_layer *layer = calloc(1, sizeof(css_layer));
	if (layer == NULL) return CSS_NOMEM;
	
	layer->name = name;
	if (layer->name) {
		lwc_string_ref(layer->name);
	}
	layer->parent = NULL;
	layer->children = NULL;
	layer->num_children = 0;
	layer->priority = 0;
	
	*result = layer;
	return CSS_OK;
}

/**
 * Destroy a CSS layer
 */
css_error css__layer_destroy(css_layer *layer)
{
	if (layer == NULL) return CSS_INVALID;
	
	/* Destroy children */
	for (uint32_t i = 0; i < layer->num_children; i++) {
		css__layer_destroy(layer->children[i]);
	}
	free(layer->children);
	
	if (layer->name) {
		lwc_string_unref(layer->name);
	}
	
	free(layer);
	return CSS_OK;
}

/**
 * Create a layer stack
 */
css_error css__layer_stack_create(css_layer_stack **result)
{
	if (result == NULL) return CSS_INVALID;
	
	css_layer_stack *stack = calloc(1, sizeof(css_layer_stack));
	if (stack == NULL) return CSS_NOMEM;
	
	stack->layers = NULL;
	stack->num_layers = 0;
	stack->current = NULL;
	
	*result = stack;
	return CSS_OK;
}

/**
 * Destroy a layer stack
 */
css_error css__layer_stack_destroy(css_layer_stack *stack)
{
	if (stack == NULL) return CSS_INVALID;
	
	/* Destroy all layers */
	for (uint32_t i = 0; i < stack->num_layers; i++) {
		css__layer_destroy(stack->layers[i]);
	}
	free(stack->layers);
	
	free(stack);
	return CSS_OK;
}

/**
 * Parse @layer rule
 * 
 * Syntax:
 *   @layer <layer-name> { <rule-list> }
 *   @layer <layer-name>;  (layer declaration)
 *   @layer <layer-name>, <layer-name>, ...; (layer order)
 */
css_error css__parse_layer_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	lwc_string *name = NULL;
	css_layer *layer = NULL;
	
	(void)c;
	(void)result;
	
	/* Expect @layer */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_ATKEYWORD) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	/* Consume @layer */
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Get layer name */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_IDENT) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}
	
	name = token->idata;
	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);
	
	/* Check for layer order (comma-separated list) */
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && token->type == CSS_TOKEN_DELIM &&
	    token->data.len == 1 && token->data.data[0] == ',') {
		/* Layer order declaration */
		/* Parse remaining layer names */
		while (token != NULL && token->type == CSS_TOKEN_DELIM &&
		       token->data.len == 1 && token->data.data[0] == ',') {
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);
			
			token = parserutils_vector_peek(vector, *ctx);
			if (token == NULL || token->type != CSS_TOKEN_IDENT) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);
			
			token = parserutils_vector_peek(vector, *ctx);
		}
		
		/* Expect semicolon */
		if (token == NULL || token->type != CSS_TOKEN_SEMICOLON) {
			*ctx = orig_ctx;
			return CSS_INVALID;
		}
		parserutils_vector_iterate(vector, ctx);
		return CSS_OK;
	}
	
	/* Check for semicolon (layer declaration) or brace (layer block) */
	if (token != NULL && token->type == CSS_TOKEN_SEMICOLON) {
		/* Layer declaration - just register the layer */
		parserutils_vector_iterate(vector, ctx);
		
		error = css__layer_create(name, &layer);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		
		/* Add to stylesheet's layer stack */
		/* Full implementation would register layer */
		
		return CSS_OK;
	}
	
	if (token != NULL && token->type == CSS_TOKEN_LEFT_BRACE) {
		/* Layer block */
		parserutils_vector_iterate(vector, ctx);
		
		error = css__layer_create(name, &layer);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		
		/* Parse rules inside layer block */
		/* Full implementation would parse nested rules */
		
		/* Expect closing brace */
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL || token->type != CSS_TOKEN_RIGHT_BRACE) {
			css__layer_destroy(layer);
			*ctx = orig_ctx;
			return CSS_INVALID;
		}
		parserutils_vector_iterate(vector, ctx);
		
		return CSS_OK;
	}
	
	*ctx = orig_ctx;
	return CSS_INVALID;
}

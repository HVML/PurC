/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright 2008 John-Mark Bell <jmb@netsurf-browser.org>
 */

#ifndef css_css__parse_language_h_
#define css_css__parse_language_h_

#include "parser-utils/stack.h"
#include "parser-utils/vector.h"

#include "csseng-functypes.h"
#include "csseng-types.h"

#include "lex/lex.h"
#include "parse/parse.h"
#include "parse/propstrings.h"

struct css_style;
/**
 * CSS namespace mapping
 */
typedef struct css_namespace {
	lwc_string *prefix;		/**< Namespace prefix */
	lwc_string *uri;		/**< Namespace URI */
} css_namespace;

/**
 * Context for a CSS language parser
 */
typedef struct css_language {
	css_stylesheet *sheet;		/**< The stylesheet to parse for */

#define STACK_CHUNK 32
	parserutils_stack *context;	/**< Context stack */

	enum {
		CHARSET_PERMITTED,
		IMPORT_PERMITTED,
		NAMESPACE_PERMITTED,
		HAD_RULE
	} state;			/**< State flag, for at-rule handling */

	/** Interned strings */
	lwc_string **strings;

	lwc_string *default_namespace;	/**< Default namespace URI */
	css_namespace *namespaces;	/**< Array of namespace mappings */
	uint32_t num_namespaces;	/**< Number of namespace mappings */
} css_language;

css_error css__language_create(css_stylesheet *sheet, css_parser *parser,
		void **language);
css_error css__language_destroy(css_language *language);

/* CSS3: Custom Properties */
css_error css__custom_property_create(css_custom_property_map **result);
css_error css__custom_property_destroy(css_custom_property_map *map);
css_error css__custom_property_set(css_custom_property_map *map,
		lwc_string *name, css_token *value);
css_error css__custom_property_get(css_custom_property_map *map,
		lwc_string *name, css_token **value);

/* CSS3: Calc Engine */
css_error css__calc_parse(const parserutils_vector *vector,
		css_calc_node **expr);
css_error css__calc_destroy(css_calc_node *expr);
css_error css__calc_evaluate(css_calc_node *expr,
		css_calc_context *context, int32_t *result, uint32_t *unit);
css_calc_node *css__calc_deep_copy(css_calc_node *expr);
bool css__calc_is_equal(css_calc_node *a, css_calc_node *b);

/* CSS3: Gradient Parser */
css_error css__gradient_parse_linear(const parserutils_vector *vector,
		css_linear_gradient **gradient);
css_error css__gradient_parse_radial(const parserutils_vector *vector,
		css_radial_gradient **gradient);
css_error css__gradient_parse_conic(const parserutils_vector *vector,
		css_conic_gradient **gradient);
void css__gradient_destroy(void *gradient);

/* CSS3: Keyframes */
css_error css__keyframes_create(lwc_string *name,
		css_keyframes_rule **result);
css_error css__keyframes_destroy(css_keyframes_rule *keyframes);
css_error css__keyframes_add_frame(css_keyframes_rule *keyframes,
		css_keyframe_selector *selector, struct css_style *style);

/* CSS3: @supports */
css_error css__supports_parse_condition(const parserutils_vector *vector,
		css_supports_condition **condition);
void css__supports_condition_destroy(css_supports_condition *condition);

/* CSS3: @layer */
css_error css__layer_create(lwc_string *name, css_layer **result);
css_error css__layer_destroy(css_layer *layer);
css_error css__layer_stack_create(css_layer_stack **result);
css_error css__layer_stack_destroy(css_layer_stack *stack);

/* CSS3: @container */
css_error css__container_parse_condition(const parserutils_vector *vector,
		css_container_condition **condition);
void css__container_condition_destroy(css_container_condition *condition);

/******************************************************************************
 * Helper functions                                                           *
 ******************************************************************************/
 /* Consume all leading whitespace tokens
 *
 * \param vector  The vector to consume from
 * \param ctx     The vector's context
 */
static inline void consumeWhitespace(const parserutils_vector *vector, int *ctx)
{
	const css_token *token = NULL;

	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
			token->type == CSS_TOKEN_S)
		parserutils_vector_iterate(vector, ctx);
}

/**
 * Determine if a token is a character
 *
 * \param token  The token to consider
 * \param c      The character to match (lowercase ASCII only)
 * \return True if the token matches, false otherwise
 */
static inline bool tokenIsChar(const css_token *token, uint8_t c)
{
	bool result = false;

	if (token != NULL && token->type == CSS_TOKEN_CHAR &&
	                lwc_string_length(token->idata) == 1) {
		char d = lwc_string_data(token->idata)[0];

		/* Ensure lowercase comparison */
		if ('A' <= d && d <= 'Z')
			d += 'a' - 'A';

		result = (d == c);
	}

	return result;
}

/** Return true at the token which starts a declaration's !important suffix. */
static inline bool css__parse_is_important_boundary(const css_token *token)
{
	return tokenIsChar(token, '!');
}

#endif

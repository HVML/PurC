/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *          http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2021 ~ 2023 Beijing FMSoft Technologies Co., Ltd.
 */

#include <assert.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

static bool css__lwc_is_ci(lwc_string *s, const char *lit)
{
	size_t sl = lwc_string_length(s);
	size_t ll = strlen(lit);
	if (sl != ll) return false;
	return strncasecmp(lwc_string_data(s), lit, ll) == 0;
}

static css_error css__parse_one_track(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool *is_auto, css_fixed *length, uint32_t *unit, int depth);

static css_error css__parse_minmax(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool *is_auto, css_fixed *length, uint32_t *unit, int depth)
{
	css_error error;
	const css_token *token;
	bool a_auto = false, b_auto = false;
	css_fixed a_len = 0, b_len = 0;
	uint32_t a_unit = UNIT_PX, b_unit = UNIT_PX;

	if (depth > 4) return CSS_INVALID;

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) return CSS_INVALID;

	consumeWhitespace(vector, ctx);
	error = css__parse_one_track(c, vector, ctx, &a_auto, &a_len, &a_unit, depth + 1);
	if (error != CSS_OK) return error;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || tokenIsChar(token, ',') == false) return CSS_INVALID;

	consumeWhitespace(vector, ctx);
	error = css__parse_one_track(c, vector, ctx, &b_auto, &b_len, &b_unit, depth + 1);
	if (error != CSS_OK) return error;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || tokenIsChar(token, ')') == false) return CSS_INVALID;

	if (!b_auto) {
		*is_auto = false;
		*length = b_len;
		*unit = b_unit;
	} else {
		*is_auto = a_auto;
		*length = a_len;
		*unit = a_unit;
	}

	return CSS_OK;
}

typedef struct {
	bool is_auto;
	css_fixed length;
	uint32_t unit;
} css__grid_track_item;

static css_error css__parse_repeat(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css__grid_track_item **items, size_t *n_items, int depth)
{
	const css_token *token;
	css__grid_track_item *list = NULL;
	size_t n = 0;
	long count = 0;

	if (depth > 4) return CSS_INVALID;

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_FUNCTION) return CSS_INVALID;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_NUMBER) return CSS_INVALID;
	count = strtol(lwc_string_data(token->idata), NULL, 10);
	if (count <= 0) return CSS_INVALID;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || tokenIsChar(token, ',') == false) return CSS_INVALID;

	for (;;) {
		bool is_auto = false;
		css_fixed length = 0;
		uint32_t unit = UNIT_PX;
		css_error error;

		consumeWhitespace(vector, ctx);
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL) {
			free(list);
			return CSS_INVALID;
		}
		if (tokenIsChar(token, ')')) {
			parserutils_vector_iterate(vector, ctx);
			break;
		}

		if (token->type == CSS_TOKEN_FUNCTION && token->idata != NULL &&
				css__lwc_is_ci(token->idata, "repeat")) {
			css__grid_track_item *inner = NULL;
			size_t inner_n = 0;
			error = css__parse_repeat(c, vector, ctx, &inner, &inner_n, depth + 1);
			if (error != CSS_OK) {
				free(list);
				return error;
			}
			if (inner_n > 0) {
				css__grid_track_item *tmp = realloc(list, (n + inner_n) * sizeof(*list));
				if (tmp == NULL) {
					free(inner);
					free(list);
					return CSS_NOMEM;
				}
				list = tmp;
				memcpy(list + n, inner, inner_n * sizeof(*list));
				n += inner_n;
			}
			free(inner);
			continue;
		}

		error = css__parse_one_track(c, vector, ctx, &is_auto, &length, &unit, depth + 1);
		if (error != CSS_OK) {
			free(list);
			return error;
		}

		css__grid_track_item *tmp = realloc(list, (n + 1) * sizeof(*list));
		if (tmp == NULL) {
			free(list);
			return CSS_NOMEM;
		}
		list = tmp;
		list[n].is_auto = is_auto;
		list[n].length = length;
		list[n].unit = unit;
		n++;
	}

	if (n == 0) {
		free(list);
		return CSS_INVALID;
	}

	css__grid_track_item *out = malloc((size_t)count * n * sizeof(*out));
	if (out == NULL) {
		free(list);
		return CSS_NOMEM;
	}

	for (long i = 0; i < count; i++) {
		memcpy(out + (size_t)i * n, list, n * sizeof(*list));
	}

	free(list);
	*items = out;
	*n_items = (size_t)count * n;
	return CSS_OK;
}

static css_error css__parse_one_track(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool *is_auto, css_fixed *length, uint32_t *unit, int depth)
{
	const css_token *token;
	bool match;
	int orig_ctx = *ctx;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) return CSS_INVALID;

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata, c->strings[AUTO],
					&match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		*is_auto = true;
		*length = 0;
		*unit = UNIT_PX;
		return CSS_OK;
	}

	if (token->type == CSS_TOKEN_FUNCTION && token->idata != NULL &&
			css__lwc_is_ci(token->idata, "minmax")) {
		return css__parse_minmax(c, vector, ctx, is_auto, length, unit, depth + 1);
	}

	if (token->type == CSS_TOKEN_DIMENSION ||
			token->type == CSS_TOKEN_NUMBER ||
			token->type == CSS_TOKEN_PERCENTAGE) {
		css_error error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, length, unit, NULL);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		*is_auto = false;
		return CSS_OK;
	}

	return CSS_INVALID;
}

css_error css__parse_grid_template_columns_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np)
{
    (void)np;
    int orig_ctx = *ctx;
    css_error error;
    const css_token *token;
    bool any = false;
    bool match;

    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL) {
        *ctx = orig_ctx;
        return CSS_INVALID;
    }

    if (token->type == CSS_TOKEN_IDENT &&
            (lwc_string_caseless_isequal(token->idata, c->strings[INHERIT],
                    &match) == lwc_error_ok && match)) {
        parserutils_vector_iterate(vector, ctx);
        return css_stylesheet_style_inherit(result, CSS_PROP_GRID_TEMPLATE_COLUMNS);
    }

    for (;;) {
        bool is_auto = false;
        css_fixed length = 0;
        uint32_t unit = UNIT_PX;

        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL) break;

        if (token->type == CSS_TOKEN_FUNCTION && token->idata != NULL &&
                css__lwc_is_ci(token->idata, "repeat")) {
            css__grid_track_item *items = NULL;
            size_t n_items = 0;
            error = css__parse_repeat(c, vector, ctx, &items, &n_items, 0);
            if (error != CSS_OK) {
                *ctx = orig_ctx;
                return error;
            }
            for (size_t i = 0; i < n_items; i++) {
                if (items[i].is_auto) {
                    error = css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_TEMPLATE_COLUMNS, 0, GRID_TEMPLATE_COLUMNS_AUTO);
                } else {
                    error = css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_TEMPLATE_COLUMNS, 0, GRID_TEMPLATE_COLUMNS_SET);
                    if (error == CSS_OK) {
                        error = css__stylesheet_style_vappend(result, 2, items[i].length, items[i].unit);
                    }
                }
                if (error != CSS_OK) {
                    free(items);
                    *ctx = orig_ctx;
                    return error;
                }
                any = true;
            }
            free(items);
            continue;
        }

        error = css__parse_one_track(c, vector, ctx, &is_auto, &length, &unit, 0);
        if (error != CSS_OK) break;

        if (is_auto) {
            error = css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_TEMPLATE_COLUMNS, 0, GRID_TEMPLATE_COLUMNS_AUTO);
        } else {
            error = css__stylesheet_style_appendOPV(result, CSS_PROP_GRID_TEMPLATE_COLUMNS, 0, GRID_TEMPLATE_COLUMNS_SET);
            if (error == CSS_OK) {
                error = css__stylesheet_style_vappend(result, 2, length, unit);
            }
        }
        if (error != CSS_OK) {
            *ctx = orig_ctx;
            return error;
        }
        any = true;
    }

    if (!any) {
        *ctx = orig_ctx;
        return CSS_INVALID;
    }

    return css__stylesheet_style_append(result, GRID_TEMPLATE_COLUMNS_END);
}

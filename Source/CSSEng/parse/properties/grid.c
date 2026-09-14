/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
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

static css_error css__grid_parse_one_track(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool *is_auto, css_fixed *length, uint32_t *unit, int depth)
{
	const css_token *token;
	bool match;
	int orig_ctx = *ctx;

	if (depth > 4) return CSS_INVALID;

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
		bool a_auto = false, b_auto = false;
		css_fixed a_len = 0, b_len = 0;
		uint32_t a_unit = UNIT_PX, b_unit = UNIT_PX;
		css_error error;

		parserutils_vector_iterate(vector, ctx);

		consumeWhitespace(vector, ctx);
		error = css__grid_parse_one_track(c, vector, ctx, &a_auto, &a_len, &a_unit, depth + 1);
		if (error != CSS_OK) return error;

		consumeWhitespace(vector, ctx);
		token = parserutils_vector_iterate(vector, ctx);
		if (token == NULL || tokenIsChar(token, ',') == false) return CSS_INVALID;

		consumeWhitespace(vector, ctx);
		error = css__grid_parse_one_track(c, vector, ctx, &b_auto, &b_len, &b_unit, depth + 1);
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

typedef struct {
	bool is_auto;
	css_fixed length;
	uint32_t unit;
} css__grid_track_item;

static css_error css__grid_parse_repeat(css_language *c,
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
			error = css__grid_parse_repeat(c, vector, ctx, &inner, &inner_n, depth + 1);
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

		error = css__grid_parse_one_track(c, vector, ctx, &is_auto, &length, &unit, depth + 1);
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

static css_error css__set_grid_template_rows_auto(css_style *style)
{
	css_error error;
	error = css__stylesheet_style_appendOPV(style, CSS_PROP_GRID_TEMPLATE_ROWS, 0, GRID_TEMPLATE_ROWS_AUTO);
	if (error != CSS_OK) {
		return error;
	}
	return css__stylesheet_style_append(style, GRID_TEMPLATE_ROWS_END);
}

static css_error css__set_grid_template_columns_auto(css_style *style)
{
	css_error error;
	error = css__stylesheet_style_appendOPV(style, CSS_PROP_GRID_TEMPLATE_COLUMNS, 0, GRID_TEMPLATE_COLUMNS_AUTO);
	if (error != CSS_OK) {
		return error;
	}
	return css__stylesheet_style_append(style, GRID_TEMPLATE_COLUMNS_END);
}

static css_error css__parse_grid_track_list(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *style,
		enum css_properties_e prop,
		uint16_t set_code,
		uint16_t auto_code,
		uint16_t end_code)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_fixed length;
	uint32_t unit;
	css_error error;
	bool any = false;

	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_CHAR && tokenIsChar(token, '/')) {
			break;
		}

		consumeWhitespace(vector, ctx);
		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL) break;

		if (token->type == CSS_TOKEN_FUNCTION && token->idata != NULL &&
				css__lwc_is_ci(token->idata, "repeat")) {
			css__grid_track_item *items = NULL;
			size_t n_items = 0;
			error = css__grid_parse_repeat(c, vector, ctx, &items, &n_items, 0);
			if (error != CSS_OK) {
				*ctx = orig_ctx;
				return error;
			}
			for (size_t i = 0; i < n_items; i++) {
				if (items[i].is_auto) {
					error = css__stylesheet_style_appendOPV(style, prop, 0, auto_code);
				} else {
					error = css__stylesheet_style_appendOPV(style, prop, 0, set_code);
					if (error == CSS_OK) {
						error = css__stylesheet_style_vappend(style, 2, items[i].length, items[i].unit);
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

		bool is_auto = false;
		error = css__grid_parse_one_track(c, vector, ctx, &is_auto, &length, &unit, 0);
		if (error != CSS_OK) {
			break;
		}

		if (is_auto) {
			error = css__stylesheet_style_appendOPV(style, prop, 0, auto_code);
		} else {
			error = css__stylesheet_style_appendOPV(style, prop, 0, set_code);
			if (error == CSS_OK) {
				error = css__stylesheet_style_vappend(style, 2, length, unit);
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

	error = css__stylesheet_style_append(style, end_code);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}
	return error;
}

static css_error css__parse_grid_auto_track_size(css_language *c,
		const parserutils_vector *vector, int *ctx,
		enum css_properties_e prop,
		uint16_t set_code,
		uint16_t auto_code,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_error error;
	bool match;
	css_fixed length;
	uint32_t unit;

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata, c->strings[AUTO],
					&match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		return css__stylesheet_style_appendOPV(result, prop, 0, auto_code);
	}

	length = 0;
	unit = UNIT_PX;
	error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, &length, &unit, result);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = css__stylesheet_style_appendOPV(result, prop, 0, set_code);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = css__stylesheet_style_vappend(result, 2, length, unit);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}
	return error;
}

static css_error css__parse_grid_auto_flow_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *style)
{
	int orig_ctx = *ctx;
	const css_token *token;
	bool match;
	bool have_dir = false;
	bool is_column = false;
	bool is_dense = false;

	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type != CSS_TOKEN_IDENT) {
			break;
		}

		if (lwc_string_caseless_isequal(token->idata, c->strings[ROW],
				&match) == lwc_error_ok && match) {
			if (have_dir) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			have_dir = true;
			is_column = false;
			parserutils_vector_iterate(vector, ctx);
		} else if (lwc_string_caseless_isequal(token->idata, c->strings[COLUMN],
				&match) == lwc_error_ok && match) {
			if (have_dir) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			have_dir = true;
			is_column = true;
			parserutils_vector_iterate(vector, ctx);
		} else if (lwc_string_caseless_isequal(token->idata, c->strings[DENSE],
				&match) == lwc_error_ok && match) {
			if (is_dense) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			is_dense = true;
			parserutils_vector_iterate(vector, ctx);
		} else {
			break;
		}

		consumeWhitespace(vector, ctx);
	}

	uint16_t v;
	if (is_column) {
		v = is_dense ? GRID_AUTO_FLOW_COLUMN_DENSE : GRID_AUTO_FLOW_COLUMN;
	} else {
		v = is_dense ? GRID_AUTO_FLOW_ROW_DENSE : GRID_AUTO_FLOW_ROW;
	}

	return css__stylesheet_style_appendOPV(style, CSS_PROP_GRID_AUTO_FLOW, 0, v);
}

css_error css__parse_grid(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token;
	bool match;
	css_error error;

	css_style *areas_style = NULL;
	css_style *rows_style = NULL;
	css_style *cols_style = NULL;
	css_style *auto_flow_style = NULL;
	css_style *auto_rows_style = NULL;
	css_style *auto_cols_style = NULL;

	error = css__stylesheet_style_create(c->sheet, &areas_style);
	if (error != CSS_OK) return error;
	error = css__stylesheet_style_create(c->sheet, &rows_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_create(c->sheet, &cols_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_create(c->sheet, &auto_flow_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_create(c->sheet, &auto_rows_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_create(c->sheet, &auto_cols_style);
	if (error != CSS_OK) goto cleanup;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		error = CSS_INVALID;
		goto cleanup;
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[INHERIT], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		error = css_stylesheet_style_inherit(areas_style, CSS_PROP_GRID_TEMPLATE_AREAS);
		if (error != CSS_OK) goto cleanup;
		error = css_stylesheet_style_inherit(rows_style, CSS_PROP_GRID_TEMPLATE_ROWS);
		if (error != CSS_OK) goto cleanup;
		error = css_stylesheet_style_inherit(cols_style, CSS_PROP_GRID_TEMPLATE_COLUMNS);
		if (error != CSS_OK) goto cleanup;
		error = css_stylesheet_style_inherit(auto_flow_style, CSS_PROP_GRID_AUTO_FLOW);
		if (error != CSS_OK) goto cleanup;
		error = css_stylesheet_style_inherit(auto_rows_style, CSS_PROP_GRID_AUTO_ROWS);
		if (error != CSS_OK) goto cleanup;
		error = css_stylesheet_style_inherit(auto_cols_style, CSS_PROP_GRID_AUTO_COLUMNS);
		if (error != CSS_OK) goto cleanup;
		goto merge;
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[NONE], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		error = css__stylesheet_style_appendOPV(areas_style,
				CSS_PROP_GRID_TEMPLATE_AREAS, 0, GRID_TEMPLATE_AREAS_NONE);
		if (error != CSS_OK) goto cleanup;
		error = css__set_grid_template_rows_auto(rows_style);
		if (error != CSS_OK) goto cleanup;
		error = css__set_grid_template_columns_auto(cols_style);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_flow_style,
				CSS_PROP_GRID_AUTO_FLOW, 0, GRID_AUTO_FLOW_ROW);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_rows_style,
				CSS_PROP_GRID_AUTO_ROWS, 0, GRID_AUTO_ROWS_AUTO);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_cols_style,
				CSS_PROP_GRID_AUTO_COLUMNS, 0, GRID_AUTO_COLUMNS_AUTO);
		if (error != CSS_OK) goto cleanup;
		goto merge;
	}

	if (token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata,
					c->strings[AUTO_FLOW], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);

		error = css__parse_grid_auto_flow_value(c, vector, ctx, auto_flow_style);
		if (error != CSS_OK) goto cleanup;

		token = parserutils_vector_peek(vector, *ctx);
		if (token != NULL && !(token->type == CSS_TOKEN_CHAR && tokenIsChar(token, '/'))) {
			error = css__parse_grid_auto_track_size(c, vector, ctx,
					CSS_PROP_GRID_AUTO_ROWS, GRID_AUTO_ROWS_SET, GRID_AUTO_ROWS_AUTO,
					auto_rows_style);
			if (error != CSS_OK) goto cleanup;
		} else {
			error = css__stylesheet_style_appendOPV(auto_rows_style,
					CSS_PROP_GRID_AUTO_ROWS, 0, GRID_AUTO_ROWS_AUTO);
			if (error != CSS_OK) goto cleanup;
		}

		token = parserutils_vector_peek(vector, *ctx);
		if (token == NULL || token->type != CSS_TOKEN_CHAR || !tokenIsChar(token, '/')) {
			error = CSS_INVALID;
			goto cleanup;
		}
		parserutils_vector_iterate(vector, ctx);

		error = css__parse_grid_track_list(c, vector, ctx, cols_style,
				CSS_PROP_GRID_TEMPLATE_COLUMNS,
				GRID_TEMPLATE_COLUMNS_SET,
				GRID_TEMPLATE_COLUMNS_AUTO,
				GRID_TEMPLATE_COLUMNS_END);
		if (error != CSS_OK) goto cleanup;

		error = css__stylesheet_style_appendOPV(areas_style,
				CSS_PROP_GRID_TEMPLATE_AREAS, 0, GRID_TEMPLATE_AREAS_NONE);
		if (error != CSS_OK) goto cleanup;
		error = css__set_grid_template_rows_auto(rows_style);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_cols_style,
				CSS_PROP_GRID_AUTO_COLUMNS, 0, GRID_AUTO_COLUMNS_AUTO);
		if (error != CSS_OK) goto cleanup;
		goto merge;
	}

	if (token->type == CSS_TOKEN_STRING) {
		bool first = true;
		bool have_row_size = false;
		bool saw_row_size = false;
#define GRID_AREAS_FIRST_APPEND(CSSVAL) (first ? \
		css__stylesheet_style_appendOPV(areas_style, \
				CSS_PROP_GRID_TEMPLATE_AREAS, 0, (CSSVAL)) : \
		css__stylesheet_style_append(areas_style, (CSSVAL)))

		while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
				token->type == CSS_TOKEN_STRING) {
			uint32_t snumber;

			token = parserutils_vector_iterate(vector, ctx);
			error = css__stylesheet_string_add(c->sheet,
					lwc_string_ref(token->idata),
					&snumber);
			if (error != CSS_OK) goto cleanup;

			error = GRID_AREAS_FIRST_APPEND(GRID_TEMPLATE_AREAS_STRING);
			if (error != CSS_OK) goto cleanup;
			error = css__stylesheet_style_append(areas_style, snumber);
			if (error != CSS_OK) goto cleanup;
			first = false;

			consumeWhitespace(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
			if (token != NULL && !(token->type == CSS_TOKEN_CHAR && tokenIsChar(token, '/')) &&
					token->type != CSS_TOKEN_STRING) {
				int tmp_ctx = *ctx;
				css_fixed length = 0;
				uint32_t unit = UNIT_PX;
				css_error perr = css__parse_unit_specifier(c, vector, &tmp_ctx, UNIT_PX, &length, &unit, result);
				if (perr == CSS_OK) {
					*ctx = tmp_ctx;
					saw_row_size = true;
					if (!have_row_size) {
						have_row_size = true;
					}
					error = css__stylesheet_style_appendOPV(rows_style, CSS_PROP_GRID_TEMPLATE_ROWS, 0, GRID_TEMPLATE_ROWS_SET);
					if (error != CSS_OK) goto cleanup;
					error = css__stylesheet_style_vappend(rows_style, 2, length, unit);
					if (error != CSS_OK) goto cleanup;
					consumeWhitespace(vector, ctx);
				} else if (have_row_size) {
					error = CSS_INVALID;
					goto cleanup;
				}
			} else if (have_row_size) {
				error = CSS_INVALID;
				goto cleanup;
			}
		}

		error = css__stylesheet_style_append(areas_style, GRID_TEMPLATE_AREAS_NONE);
		if (error != CSS_OK) goto cleanup;

		if (saw_row_size) {
			error = css__stylesheet_style_append(rows_style, GRID_TEMPLATE_ROWS_END);
			if (error != CSS_OK) goto cleanup;
		} else {
			error = css__set_grid_template_rows_auto(rows_style);
			if (error != CSS_OK) goto cleanup;
		}

		token = parserutils_vector_peek(vector, *ctx);
		if (token != NULL && token->type == CSS_TOKEN_CHAR && tokenIsChar(token, '/')) {
			parserutils_vector_iterate(vector, ctx);
			error = css__parse_grid_track_list(c, vector, ctx, cols_style,
					CSS_PROP_GRID_TEMPLATE_COLUMNS,
					GRID_TEMPLATE_COLUMNS_SET,
					GRID_TEMPLATE_COLUMNS_AUTO,
					GRID_TEMPLATE_COLUMNS_END);
			if (error != CSS_OK) goto cleanup;
		} else {
			error = css__set_grid_template_columns_auto(cols_style);
			if (error != CSS_OK) goto cleanup;
		}

		error = css__stylesheet_style_appendOPV(auto_flow_style,
				CSS_PROP_GRID_AUTO_FLOW, 0, GRID_AUTO_FLOW_ROW);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_rows_style,
				CSS_PROP_GRID_AUTO_ROWS, 0, GRID_AUTO_ROWS_AUTO);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_cols_style,
				CSS_PROP_GRID_AUTO_COLUMNS, 0, GRID_AUTO_COLUMNS_AUTO);
		if (error != CSS_OK) goto cleanup;
		goto merge;
	}

	error = css__parse_grid_track_list(c, vector, ctx, rows_style,
			CSS_PROP_GRID_TEMPLATE_ROWS,
			GRID_TEMPLATE_ROWS_SET,
			GRID_TEMPLATE_ROWS_AUTO,
			GRID_TEMPLATE_ROWS_END);
	if (error != CSS_OK) goto cleanup;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || token->type != CSS_TOKEN_CHAR || !tokenIsChar(token, '/')) {
		error = CSS_INVALID;
		goto cleanup;
	}
	parserutils_vector_iterate(vector, ctx);

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && token->type == CSS_TOKEN_IDENT &&
			(lwc_string_caseless_isequal(token->idata, c->strings[AUTO_FLOW], &match) == lwc_error_ok && match)) {
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);

		error = css__parse_grid_auto_flow_value(c, vector, ctx, auto_flow_style);
		if (error != CSS_OK) goto cleanup;

		token = parserutils_vector_peek(vector, *ctx);
		if (token != NULL && !css__parse_is_important_boundary(token)) {
			error = css__parse_grid_auto_track_size(c, vector, ctx,
					CSS_PROP_GRID_AUTO_COLUMNS, GRID_AUTO_COLUMNS_SET, GRID_AUTO_COLUMNS_AUTO,
					auto_cols_style);
			if (error != CSS_OK) goto cleanup;
		} else {
			error = css__stylesheet_style_appendOPV(auto_cols_style,
					CSS_PROP_GRID_AUTO_COLUMNS, 0, GRID_AUTO_COLUMNS_AUTO);
			if (error != CSS_OK) goto cleanup;
		}

		error = css__stylesheet_style_appendOPV(areas_style,
				CSS_PROP_GRID_TEMPLATE_AREAS, 0, GRID_TEMPLATE_AREAS_NONE);
		if (error != CSS_OK) goto cleanup;
		error = css__set_grid_template_columns_auto(cols_style);
		if (error != CSS_OK) goto cleanup;
		error = css__stylesheet_style_appendOPV(auto_rows_style,
				CSS_PROP_GRID_AUTO_ROWS, 0, GRID_AUTO_ROWS_AUTO);
		if (error != CSS_OK) goto cleanup;
		goto merge;
	}

	error = css__parse_grid_track_list(c, vector, ctx, cols_style,
			CSS_PROP_GRID_TEMPLATE_COLUMNS,
			GRID_TEMPLATE_COLUMNS_SET,
			GRID_TEMPLATE_COLUMNS_AUTO,
			GRID_TEMPLATE_COLUMNS_END);
	if (error != CSS_OK) goto cleanup;

	error = css__stylesheet_style_appendOPV(areas_style,
			CSS_PROP_GRID_TEMPLATE_AREAS, 0, GRID_TEMPLATE_AREAS_NONE);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_appendOPV(auto_flow_style,
			CSS_PROP_GRID_AUTO_FLOW, 0, GRID_AUTO_FLOW_ROW);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_appendOPV(auto_rows_style,
			CSS_PROP_GRID_AUTO_ROWS, 0, GRID_AUTO_ROWS_AUTO);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_style_appendOPV(auto_cols_style,
			CSS_PROP_GRID_AUTO_COLUMNS, 0, GRID_AUTO_COLUMNS_AUTO);
	if (error != CSS_OK) goto cleanup;

merge:
	error = css__stylesheet_merge_style(result, areas_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_merge_style(result, rows_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_merge_style(result, cols_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_merge_style(result, auto_flow_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_merge_style(result, auto_rows_style);
	if (error != CSS_OK) goto cleanup;
	error = css__stylesheet_merge_style(result, auto_cols_style);
	if (error != CSS_OK) goto cleanup;

cleanup:
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}
	if (auto_cols_style) css__stylesheet_style_destroy(auto_cols_style);
	if (auto_rows_style) css__stylesheet_style_destroy(auto_rows_style);
	if (auto_flow_style) css__stylesheet_style_destroy(auto_flow_style);
	if (cols_style) css__stylesheet_style_destroy(cols_style);
	if (rows_style) css__stylesheet_style_destroy(rows_style);
	if (areas_style) css__stylesheet_style_destroy(areas_style);

	return error;
}

/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 * Copyright (C) 2021 Beijing FMSoft Technologies Co., Ltd.
 */

#include <string.h>
#include <stdlib.h>

#include "lex/lex.h"
#include "parser-input/inputstream.h"
#include "parser-utils/vector.h"
#include "parse/propstrings.h"
#include "parse/language.h"
#include "parse/properties/properties.h"
#include "select/arena.h"
#include "select/computed.h"
#include "select/dispatch.h"
#include "select/propget.h"
#include "select/propset.h"
#include "select/select.h"
#include "select/stylesheet.h"
#include "utils/parserutilserror.h"
#include "utils/utils.h"

void css__computed_background_gradients_destroy(css_computed_style *style);
void css__computed_filter_properties_destroy(css_computed_style *style);

uint8_t get_row_gap(const css_computed_style *style, css_fixed *length, css_unit *unit);
uint8_t get_grid_template_areas(const css_computed_style *style, lwc_string ***rows);
uint8_t get_grid_auto_flow(const css_computed_style *style);
uint8_t get_grid_auto_rows(const css_computed_style *style, css_fixed *length, css_unit *unit);
uint8_t get_grid_auto_columns(const css_computed_style *style, css_fixed *length, css_unit *unit);
uint8_t get_grid_area(const css_computed_style *style, lwc_string **name);

static css_error compute_absolute_color(css_computed_style *style,
		uint8_t (*get)(const css_computed_style *style,
				css_color *color),
		css_error (*set)(css_computed_style *style,
				uint8_t type, css_color color));
static css_error compute_border_colors(css_computed_style *style);

static css_error compute_absolute_border_width(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_border_side_width(css_computed_style *style,
		const css_hint_length *ex_size,
		uint8_t (*get)(const css_computed_style *style,
				css_fixed *len, css_unit *unit),
		css_error (*set)(css_computed_style *style, uint8_t type,
				css_fixed len, css_unit unit));
static css_error compute_absolute_sides(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_clip(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_line_height(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_margins(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_padding(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_vertical_align(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_border_image_width(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_border_image_outset(css_computed_style *style,
		const css_hint_length *ex_size);
static css_error compute_absolute_length(css_computed_style *style,
		const css_hint_length *ex_size,
		uint8_t (*get)(const css_computed_style *style,
				css_fixed *len, css_unit *unit),
		css_error (*set)(css_computed_style *style, uint8_t type,
				css_fixed len, css_unit unit));
static css_error compute_absolute_length_pair(css_computed_style *style,
		const css_hint_length *ex_size,
		uint8_t (*get)(const css_computed_style *style,
				css_fixed *len1, css_unit *unit1,
				css_fixed *len2, css_unit *unit2),
		css_error (*set)(css_computed_style *style, uint8_t type,
				css_fixed len1, css_unit unit1,
				css_fixed len2, css_unit unit2));

#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_THREADS__))
#define CSSENG_THREAD_LOCAL _Thread_local
#elif defined(__GNUC__) || defined(__clang__)
#define CSSENG_THREAD_LOCAL __thread
#else
#define CSSENG_THREAD_LOCAL
#endif

static CSSENG_THREAD_LOCAL css_stylesheet *css__var_parse_sheet;

static const size_t css__var_resolve_max_depth = 100;
static const size_t css__var_serialized_value_max = 64 * 1024;

static css_error css__var_parse_resolve(void *pw, const char *base,
		lwc_string *rel, lwc_string **abs)
{
	(void) pw;
	(void) base;

	if (rel == NULL || abs == NULL) {
		return CSS_BADPARM;
	}

	*abs = lwc_string_ref(rel);
	return CSS_OK;
}

static css_error css__var_parse_sheet_init(void)
{
	if (css__var_parse_sheet != NULL) {
		return CSS_OK;
	}

	css_stylesheet *sheet = calloc(1, sizeof(*sheet));
	if (sheet == NULL) {
		return CSS_NOMEM;
	}

	sheet->url = strdup("");
	if (sheet->url == NULL) {
		free(sheet);
		return CSS_NOMEM;
	}

	css_error error = css__propstrings_get(&sheet->propstrings);
	if (error != CSS_OK) {
		free(sheet->url);
		free(sheet);
		return error;
	}

	sheet->resolve = css__var_parse_resolve;
	sheet->resolve_pw = NULL;

	css__var_parse_sheet = sheet;
	return CSS_OK;
}

static void css__var_parse_sheet_reset_strings(css_stylesheet *sheet)
{
	if (sheet == NULL || sheet->string_vector == NULL) {
		return;
	}

	for (uint32_t i = 0; i < sheet->string_vector_c; i++) {
		if (sheet->string_vector[i] != NULL) {
			lwc_string_unref(sheet->string_vector[i]);
		}
	}
	free(sheet->string_vector);
	sheet->string_vector = NULL;
	sheet->string_vector_l = 0;
	sheet->string_vector_c = 0;
}

static void css__var_parse_sheet_destroy(css_stylesheet **sheet_ptr)
{
	css_stylesheet *sheet;

	if (sheet_ptr == NULL || *sheet_ptr == NULL) {
		return;
	}

	sheet = *sheet_ptr;
	css__var_parse_sheet_reset_strings(sheet);
	css_stylesheet_destroy(sheet);
	*sheet_ptr = NULL;
}

css_error css_computed_var_parser_cleanup(void)
{
	css__var_parse_sheet_destroy(&css__var_parse_sheet);
	return CSS_OK;
}

static css_error css__ensure_serialized_buffer_capacity(char **buf,
		size_t *cap, size_t len, size_t extra_needed)
{
	size_t required;
	size_t new_cap;
	char *tmp;

	if (buf == NULL || cap == NULL) {
		return CSS_BADPARM;
	}

	if (len > css__var_serialized_value_max ||
			extra_needed > css__var_serialized_value_max - len) {
		return CSS_NOMEM;
	}

	required = len + extra_needed;
	if (required <= *cap) {
		return CSS_OK;
	}

	new_cap = (*cap == 0) ? 64 : *cap;
	while (required > new_cap) {
		if (new_cap >= css__var_serialized_value_max) {
			return CSS_NOMEM;
		}

		new_cap *= 2;
		if (new_cap > css__var_serialized_value_max) {
			new_cap = css__var_serialized_value_max;
		}
	}

	tmp = realloc(*buf, new_cap);
	if (tmp == NULL) {
		return CSS_NOMEM;
	}

	*buf = tmp;
	*cap = new_cap;
	return CSS_OK;
}

static css_error css__tokenise_value(const char *value,
		parserutils_vector **out_vector,
		parserutils_inputstream **out_stream,
		css_lexer **out_lexer)
{
	parserutils_error perror;
	css_error error;

	*out_vector = NULL;
	*out_stream = NULL;
	*out_lexer = NULL;

	if (value == NULL) {
		return CSS_BADPARM;
	}

	parserutils_inputstream *stream = NULL;
	perror = parserutils_inputstream_create("UTF-8", 0, NULL, &stream);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	perror = parserutils_inputstream_append(stream,
			(const uint8_t *) value, strlen(value));
	if (perror != PARSERUTILS_OK) {
		parserutils_inputstream_destroy(stream);
		return css_error_from_parserutils_error(perror);
	}

	perror = parserutils_inputstream_append(stream, NULL, 0);
	if (perror != PARSERUTILS_OK) {
		parserutils_inputstream_destroy(stream);
		return css_error_from_parserutils_error(perror);
	}

	css_lexer *lexer = NULL;
	error = css__lexer_create(stream, &lexer);
	if (error != CSS_OK) {
		parserutils_inputstream_destroy(stream);
		return error;
	}

	parserutils_vector *vector = NULL;
	perror = parserutils_vector_create(sizeof(css_token), 32, &vector);
	if (perror != PARSERUTILS_OK) {
		css__lexer_destroy(lexer);
		parserutils_inputstream_destroy(stream);
		return css_error_from_parserutils_error(perror);
	}

	while (true) {
		css_token *t;
		error = css__lexer_get_token(lexer, &t);
		if (error != CSS_OK) {
			parserutils_vector_destroy(vector);
			css__lexer_destroy(lexer);
			parserutils_inputstream_destroy(stream);
			return error;
		}

		if (t->type == CSS_TOKEN_EOF) {
			break;
		}

		if (t->type == CSS_TOKEN_COMMENT) {
			continue;
		}

		if (t->type < CSS_TOKEN_LAST_INTERN && t->data.data != NULL) {
			lwc_error lerror = lwc_intern_string((char *) t->data.data,
					t->data.len, &t->idata);
			if (lerror != lwc_error_ok) {
				parserutils_vector_destroy(vector);
				css__lexer_destroy(lexer);
				parserutils_inputstream_destroy(stream);
				return css_error_from_lwc_error(lerror);
			}
		} else {
			t->idata = NULL;
		}

		perror = parserutils_vector_append(vector, t);
		if (perror != PARSERUTILS_OK) {
			parserutils_vector_destroy(vector);
			css__lexer_destroy(lexer);
			parserutils_inputstream_destroy(stream);
			return css_error_from_parserutils_error(perror);
		}
	}

	*out_vector = vector;
	*out_stream = stream;
	*out_lexer = lexer;
	return CSS_OK;
}

static void css__discard_token_vector(parserutils_vector *vector)
{
	int32_t ctx = 0;
	const css_token *tok;

	if (vector == NULL) {
		return;
	}

	while ((tok = parserutils_vector_iterate(vector, &ctx)) != NULL) {
		if (tok->idata != NULL) {
			lwc_string_unref(tok->idata);
		}
	}

	parserutils_vector_destroy(vector);
}

/**
 * Binary-search the sparse prop_specificity_map for a given property.
 *
 * \param style          The computed style.
 * \param property_index  CSS_PROP_* longhand index.
 * \return Pointer to the matching entry, or NULL if not found.
 */
static const css_computed_prop_specificity *
css__spec_map_find(const css_computed_style *style, uint16_t property_index)
{
	if (style->prop_specificity_map == NULL ||
	    style->prop_specificity_count == 0)
		return NULL;

	uint32_t lo = 0, hi = style->prop_specificity_count;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		uint16_t idx =
			style->prop_specificity_map[mid].property_index;
		if (idx < property_index)
			lo = mid + 1;
		else if (idx > property_index)
			hi = mid;
		else
			return &style->prop_specificity_map[mid];
	}
	return NULL;
}

static css_error css__cascade_style_unconditional(css_computed_style *style,
		css_style *parsed, uint32_t var_specificity, uint8_t var_origin)
{
	css_select_state state;
	memset(&state, 0, sizeof(state));
	state.current_pseudo = CSS_PSEUDO_ELEMENT_NONE;
	state.computed = style;
	state.handler = NULL;
	state.pw = NULL;
	state.current_specificity = var_specificity;
	state.current_origin = var_origin;

	/* Populate state.props from the specificity map so that
	 * prop_dispatch handlers' css__outranks_existing sees the
	 * cascade-set specificities and can compare them against
	 * the var() declaration's specificity. */
	if (style->prop_specificity_map != NULL) {
		for (uint32_t i = 0; i < style->prop_specificity_count; i++) {
			const css_computed_prop_specificity *entry =
				&style->prop_specificity_map[i];
			uint16_t prop = entry->property_index;
			state.props[prop][CSS_PSEUDO_ELEMENT_NONE].set = 1;
			state.props[prop][CSS_PSEUDO_ELEMENT_NONE].specificity =
				entry->specificity;
			state.props[prop][CSS_PSEUDO_ELEMENT_NONE].origin =
				entry->origin;
		}
	}

	css_style s = *parsed;
	while (s.used > 0) {
		css_code_t opv = *s.bytecode;
		advance_bytecode(&s, sizeof(opv));
		opcode_t op = getOpcode(opv);
		if (op >= CSS_N_PROPERTIES)
			return CSS_INVALID;
		css_error error = prop_dispatch[op].cascade(opv, &s, &state);
		if (error != CSS_OK) {
			return error;
		}
	}

	return CSS_OK;
}

static css_error css__resolve_var_value(const css_computed_style *style,
		const char *input,
		lwc_string **stack, size_t stack_len,
		size_t depth,
		char **output);

static css_error css__append_token_text(const css_token *token,
		char **buf, size_t *len, size_t *cap)
{
	const uint8_t *data = token->data.data;
	size_t tlen = token->data.len;
	size_t required_extra;
	if (token->idata != NULL && token->type < CSS_TOKEN_LAST_INTERN) {
		data = (const uint8_t *) lwc_string_data(token->idata);
		tlen = lwc_string_length(token->idata);
	}
	bool is_func = (token->type == CSS_TOKEN_FUNCTION);
	bool is_hash = (token->type == CSS_TOKEN_HASH);
	bool is_uri = (token->type == CSS_TOKEN_URI);
	bool is_pct = (token->type == CSS_TOKEN_PERCENTAGE);
	bool is_ws = (token->type == CSS_TOKEN_S);
	if (is_ws) {
		data = NULL;
		tlen = 0;
	}
	size_t extra = (is_func ? 1 : 0) + (is_hash ? 1 : 0) +
			(is_uri ? 7 : 0) + (is_pct ? 1 : 0) + (is_ws ? 1 : 0);

	if (tlen == 0 && extra == 0) {
		return CSS_OK;
	}

	if (tlen > css__var_serialized_value_max ||
			extra + 1 > css__var_serialized_value_max - tlen) {
		return CSS_NOMEM;
	}
	required_extra = tlen + extra + 1;
	if (required_extra > 0) {
		css_error error = css__ensure_serialized_buffer_capacity(
				buf, cap, *len, required_extra);
		if (error != CSS_OK) {
			return error;
		}
	}

	if (tlen > 0) {
		if (is_hash) {
			(*buf)[*len] = '#';
			(*len)++;
		} else if (is_uri) {
			memcpy(*buf + *len, "url(\"", 5);
			*len += 5;
		}
		memcpy(*buf + *len, data, tlen);
		*len += tlen;
	}
	if (is_ws) {
		(*buf)[*len] = ' ';
		(*len)++;
	}
	if (is_func) {
		(*buf)[*len] = '(';
		(*len)++;
	} else if (is_uri) {
		(*buf)[*len] = '"';
		(*len)++;
		(*buf)[*len] = ')';
		(*len)++;
	} else if (is_pct) {
		(*buf)[*len] = '%';
		(*len)++;
	}
	(*buf)[*len] = '\0';
	return CSS_OK;
}

static void css__skip_ws_tokens(const parserutils_vector *vector, int32_t *ctx)
{
	const css_token *token;
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type != CSS_TOKEN_S) {
			break;
		}
		(*ctx)++;
	}
}

static bool css__stack_contains(lwc_string **stack, size_t len, lwc_string *name)
{
	for (size_t i = 0; i < len; i++) {
		bool match = false;
		if (lwc_string_isequal(stack[i], name, &match) == lwc_error_ok && match) {
			return true;
		}
	}
	return false;
}

static char *css__lwc_to_cstring(lwc_string *s)
{
	if (s == NULL) {
		return NULL;
	}
	size_t n = lwc_string_length(s);
	char *out = malloc(n + 1);
	if (out == NULL) {
		return NULL;
	}
	memcpy(out, lwc_string_data(s), n);
	out[n] = '\0';
	return out;
}

static const css_computed_custom_property_item *css__find_custom_property(
		const css_computed_style *style, lwc_string *name)
{
	if (style == NULL || name == NULL) {
		return NULL;
	}

	for (uint32_t i = 0; i < style->custom_property_count; i++) {
		const css_computed_custom_property_item *it = &style->custom_properties[i];
		if (it->name == NULL || it->value == NULL) {
			continue;
		}
		bool match = false;
		if (lwc_string_isequal(it->name, name, &match) == lwc_error_ok && match) {
			return it;
		}
	}

	return NULL;
}

static css_error css__resolve_var_tokens_range(const css_computed_style *style,
		const parserutils_vector *vector, int32_t *ctx, int32_t end_limit,
		lwc_string **stack, size_t stack_len,
		size_t resolve_depth,
		char **buf, size_t *len, size_t *cap)
{
	const css_token *token;

	if (resolve_depth > css__var_resolve_max_depth) {
		return CSS_INVALID;
	}

	while (*ctx < end_limit && (token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (token->type == CSS_TOKEN_FUNCTION) {
			bool match = false;
			/* env() function: environment variables are
			 * unresolvable from the stylesheet alone.
			 * Return CSS_INVALID so the caller falls back
			 * to the fallback value or skips this property. */
			if (lwc_string_caseless_isequal(token->idata,
					css__var_parse_sheet->propstrings[LIBCSS_ENV],
					&match) == lwc_error_ok && match) {
				return CSS_INVALID;
			}
			if (lwc_string_caseless_isequal(token->idata,
					css__var_parse_sheet->propstrings[VAR],
					&match) == lwc_error_ok && match) {
				(*ctx)++;

				css__skip_ws_tokens(vector, ctx);
				const css_token *name_tok = parserutils_vector_peek(vector, *ctx);
				if (name_tok == NULL || name_tok->type != CSS_TOKEN_IDENT) {
					return CSS_INVALID;
				}

				const char *name_data = lwc_string_data(name_tok->idata);
				if (name_data == NULL || name_data[0] != '-' || name_data[1] != '-') {
					return CSS_INVALID;
				}

				lwc_string *var_name = name_tok->idata;
				(*ctx)++;

				css__skip_ws_tokens(vector, ctx);

				int32_t inner_ctx = *ctx;
				int paren_depth = 1;
				int32_t comma_ctx = -1;

				while (inner_ctx < end_limit &&
						(token = parserutils_vector_peek(vector, inner_ctx)) != NULL) {
					if (token->type == CSS_TOKEN_FUNCTION) {
						paren_depth++;
					} else if (tokenIsChar(token, '(')) {
						paren_depth++;
					} else if (tokenIsChar(token, ')')) {
						paren_depth--;
						if (paren_depth == 0) {
							break;
						}
					} else if (paren_depth == 1 && tokenIsChar(token, ',') && comma_ctx < 0) {
						comma_ctx = inner_ctx;
					}
					inner_ctx++;
				}

				int32_t close_ctx = inner_ctx;

				bool has_fallback = (comma_ctx >= 0);
				char *replacement = NULL;
				css_error error = CSS_OK;

				if (css__stack_contains(stack, stack_len, var_name)) {
					error = CSS_INVALID;
				} else {
					const css_computed_custom_property_item *cp =
							css__find_custom_property(style, var_name);
					if (cp != NULL) {
						lwc_string *new_stack[stack_len + 1];
						for (size_t si = 0; si < stack_len; si++) {
							new_stack[si] = stack[si];
						}
						new_stack[stack_len] = var_name;
						char *cp_value = css__lwc_to_cstring(cp->value);
						if (cp_value == NULL) {
							return CSS_NOMEM;
						}
						error = css__resolve_var_value(style,
								cp_value,
								new_stack, stack_len + 1,
								resolve_depth + 1,
								&replacement);
						free(cp_value);
					} else {
						error = CSS_INVALID;
					}
				}

				if (error != CSS_OK) {
					if (has_fallback) {
						int32_t fb_ctx = comma_ctx + 1;
						css__skip_ws_tokens(vector, &fb_ctx);
						size_t fb_len = 0;
						size_t fb_cap = 0;
						char *fb_buf = NULL;
						error = css__resolve_var_tokens_range(style, vector, &fb_ctx, close_ctx,
								stack, stack_len, resolve_depth + 1,
								&fb_buf, &fb_len, &fb_cap);
						if (error == CSS_OK) {
							replacement = fb_buf;
						} else {
							free(fb_buf);
						}
					}
				}

				if (replacement == NULL) {
					return CSS_INVALID;
				}

				size_t rep_len = strlen(replacement);
				error = css__ensure_serialized_buffer_capacity(
						buf, cap, *len, rep_len + 1);
				if (error != CSS_OK) {
					free(replacement);
					return error;
				}
				memcpy(*buf + *len, replacement, rep_len);
				*len += rep_len;
				(*buf)[*len] = '\0';
				free(replacement);

				if (close_ctx >= end_limit ||
						tokenIsChar(parserutils_vector_peek(vector, close_ctx), ')') == false) {
					return CSS_INVALID;
				}

				*ctx = close_ctx + 1;
				continue;
			}
		}

		css_error error = css__append_token_text(token, buf, len, cap);
		if (error != CSS_OK) {
			return error;
		}
		(*ctx)++;
	}

	return CSS_OK;
}

static css_error css__resolve_var_value(const css_computed_style *style,
		const char *input,
		lwc_string **stack, size_t stack_len,
		size_t resolve_depth,
		char **output)
{
	if (resolve_depth > css__var_resolve_max_depth) {
		return CSS_INVALID;
	}

	css_error error = css__var_parse_sheet_init();
	if (error != CSS_OK) {
		return error;
	}

	parserutils_vector *vector = NULL;
	parserutils_inputstream *stream = NULL;
	css_lexer *lexer = NULL;

	*output = NULL;

	error = css__tokenise_value(input, &vector, &stream, &lexer);
	if (error != CSS_OK) {
		return error;
	}

	size_t len = 0;
	size_t cap = 0;
	char *buf = NULL;
	int32_t ctx = 0;
	int32_t end_ctx = 0;
	while (parserutils_vector_peek(vector, end_ctx) != NULL) {
		end_ctx++;
	}

	error = css__resolve_var_tokens_range(style, vector, &ctx, end_ctx,
			stack, stack_len, resolve_depth, &buf, &len, &cap);

	if (error == CSS_OK) {
		*output = (buf != NULL) ? buf : strdup("");
		if (*output == NULL) {
			error = CSS_NOMEM;
		}
	} else {
		free(buf);
	}

	css__discard_token_vector(vector);
	css__lexer_destroy(lexer);
	parserutils_inputstream_destroy(stream);
	return error;
}

static css_error css__computed_style_clone(const css_computed_style *src,
		css_computed_style **out)
{
	if (src == NULL || out == NULL) {
		return CSS_BADPARM;
	}

	css_computed_style *dst;
	css_error error = css__computed_style_create(&dst);
	if (error != CSS_OK) {
		return error;
	}

	/* Preserve the source calc index space before property composition.
	 * Property-specific compose functions may append private copies and
	 * rewrite their own indexes; they must not subsequently be overwritten.
	 * Those properties deliberately retain independent appended copies: the
	 * current calc arena has no reference counts and overwrite paths destroy
	 * slots directly, so sharing an equal pre-copied slot is unsafe. This
	 * trades one extra clone-time copy for unambiguous slot ownership. */
	if (src->calc_expression_count > 0 && src->calc_expressions != NULL) {
		dst->calc_expression_count = src->calc_expression_count;
		dst->calc_expressions = calloc((size_t)src->calc_expression_count,
				sizeof(css_calc_node *));
		if (dst->calc_expressions == NULL) {
			css_computed_style_destroy(dst);
			return CSS_NOMEM;
		}
		for (uint32_t i = 0; i < src->calc_expression_count; i++) {
			if (src->calc_expressions[i] != NULL) {
				dst->calc_expressions[i] =
					css__calc_deep_copy(src->calc_expressions[i]);
				if (dst->calc_expressions[i] == NULL) {
					css_computed_style_destroy(dst);
					return CSS_NOMEM;
				}
			}
		}
	}

	for (size_t i = 0; i < CSS_N_PROPERTIES; i++) {
		error = prop_dispatch[i].compose(src, src, dst);
		if (error != CSS_OK) {
			css_computed_style_destroy(dst);
			return error;
		}
	}

	if (src->custom_properties != NULL && src->custom_property_count > 0) {
		css_computed_custom_property_item *out_props = calloc(
				src->custom_property_count, sizeof(*out_props));
		if (out_props == NULL) {
			css_computed_style_destroy(dst);
			return CSS_NOMEM;
		}

		for (uint32_t i = 0; i < src->custom_property_count; i++) {
			if (src->custom_properties[i].name != NULL) {
				out_props[i].name = lwc_string_ref(src->custom_properties[i].name);
			}
			if (src->custom_properties[i].value != NULL) {
				out_props[i].value = lwc_string_ref(src->custom_properties[i].value);
			}
			out_props[i].specificity = src->custom_properties[i].specificity;
			out_props[i].origin = src->custom_properties[i].origin;
			out_props[i].important = src->custom_properties[i].important;
		}

		dst->custom_property_count = src->custom_property_count;
		dst->custom_properties = out_props;
	}

	if (src->var_refs != NULL && src->var_ref_count > 0) {
		css_computed_var_ref_item *out_refs = calloc(
				src->var_ref_count, sizeof(*out_refs));
		if (out_refs == NULL) {
			css_computed_style_destroy(dst);
			return CSS_NOMEM;
		}

		for (uint32_t i = 0; i < src->var_ref_count; i++) {
			if (src->var_refs[i].property_name != NULL) {
				out_refs[i].property_name =
						lwc_string_ref(src->var_refs[i].property_name);
			}
			if (src->var_refs[i].value != NULL) {
				out_refs[i].value =
						lwc_string_ref(src->var_refs[i].value);
			}
			out_refs[i].property_index =
					src->var_refs[i].property_index;
			out_refs[i].specificity =
					src->var_refs[i].specificity;
			out_refs[i].important =
					src->var_refs[i].important;
			out_refs[i].origin =
					src->var_refs[i].origin;
		}

		dst->var_ref_count = src->var_ref_count;
		dst->var_refs = out_refs;

		if (src->prop_specificity_map != NULL &&
		    src->prop_specificity_count > 0) {
			dst->prop_specificity_map = malloc(
				src->prop_specificity_count *
				sizeof(css_computed_prop_specificity));
			if (dst->prop_specificity_map == NULL) {
				css_computed_style_destroy(dst);
				return CSS_NOMEM;
			}
			memcpy(dst->prop_specificity_map,
				src->prop_specificity_map,
				src->prop_specificity_count *
				sizeof(css_computed_prop_specificity));
			dst->prop_specificity_count =
				src->prop_specificity_count;
		}
	}

	*out = dst;
	return CSS_OK;
}

static css_error css__apply_resolved_property(css_computed_style *style,
		lwc_string *property_name, const char *resolved_value,
		uint32_t var_specificity, uint8_t var_origin);

static css_error css__resolve_var_refs_atomic(css_computed_style **style)
{
	css_computed_style *src;
	css_computed_style *candidate = NULL;

	if (style == NULL || *style == NULL) {
		return CSS_BADPARM;
	}

	src = *style;
	if (src->var_refs == NULL || src->var_ref_count == 0) {
		return CSS_OK;
	}
	
	css_error error = css__computed_style_clone(src, &candidate);
	if (error != CSS_OK) {
		return error;
	}

	for (uint32_t i = 0; i < src->var_ref_count; i++) {
		const css_computed_var_ref_item *it = &src->var_refs[i];
		if (it->property_name == NULL || it->value == NULL) {
			continue;
		}

		char *resolved = NULL;
		char *input = css__lwc_to_cstring(it->value);
		if (input == NULL) {
			css_computed_style_destroy(candidate);
			return CSS_NOMEM;
		}
		error = css__resolve_var_value(candidate,
				input,
				NULL, 0, 0, &resolved);
		free(input);
		if (error == CSS_OK && resolved != NULL) {
			error = css__apply_resolved_property(candidate,
				it->property_name, resolved,
				it->specificity, it->origin);
			free(resolved);
			if (error == CSS_NOMEM) {
				css_computed_style_destroy(candidate);
				return error;
			}
		} else {
			free(resolved);
		}
	}

	css_computed_style_destroy(src);
	*style = candidate;
	return CSS_OK;
}

css_error css__computed_style_resolve_var_refs(css_computed_style **style)
{
	return css__resolve_var_refs_atomic(style);
}

static css_error css__apply_resolved_property(css_computed_style *style,
		lwc_string *property_name, const char *resolved_value,
		uint32_t var_specificity, uint8_t var_origin)
{
	if (style == NULL || property_name == NULL || resolved_value == NULL) {
		return CSS_BADPARM;
	}

	css_error error = css__var_parse_sheet_init();
	if (error != CSS_OK) {
		return error;
	}

	int prop = -1;
	for (int i = FIRST_PROP; i <= LAST_PROP; i++) {
		bool match = false;
		if (lwc_string_caseless_isequal(property_name,
				css__var_parse_sheet->propstrings[i],
				&match) == lwc_error_ok && match) {
			prop = i;
			break;
		}
	}
	if (prop < 0) {
		return CSS_INVALID;
	}

	css_prop_handler handler = property_handlers[prop - FIRST_PROP];
	if (handler == NULL) {
		return CSS_INVALID;
	}

	parserutils_vector *vector = NULL;
	parserutils_inputstream *stream = NULL;
	css_lexer *lexer = NULL;

	error = css__tokenise_value(resolved_value, &vector, &stream, &lexer);
	if (error != CSS_OK) {
		return error;
	}

	css_language c;
	memset(&c, 0, sizeof(c));
	c.sheet = css__var_parse_sheet;
	c.strings = css__var_parse_sheet->propstrings;

	css_style *parsed = NULL;
	error = css__stylesheet_style_create(css__var_parse_sheet, &parsed);
	if (error != CSS_OK) {
		css__discard_token_vector(vector);
		css__lexer_destroy(lexer);
		parserutils_inputstream_destroy(stream);
		return error;
	}

	int ctx = 0;
	error = handler(&c, vector, &ctx, parsed);
	/* For var() resolution, be lenient */
	if (error == CSS_OK) {
		while (true) {
			const css_token *t = parserutils_vector_peek(vector, ctx);
			if (t == NULL) {
				break;
			}
			if (t->type == CSS_TOKEN_S) {
				ctx++;
				continue;
			}
			break;
		}
	}

	if (error == CSS_OK) {
		error = css__cascade_style_unconditional(style, parsed,
				var_specificity, var_origin);
	}

	css__stylesheet_style_destroy(parsed);
	css__discard_token_vector(vector);
	css__lexer_destroy(lexer);
	parserutils_inputstream_destroy(stream);
	css__var_parse_sheet_reset_strings(css__var_parse_sheet);
	return error;
}

/**
 * Create a computed style
 *
 * \param result  Pointer to location to receive result
 * \return CSS_OK on success,
 *         CSS_NOMEM on memory exhaustion,
 *         CSS_BADPARM on bad parameters.
 */
css_error css__computed_style_create(css_computed_style **result)
{
	css_computed_style *s;

	if (result == NULL)
		return CSS_BADPARM;

	s = calloc(1, sizeof(css_computed_style));
	if (s == NULL)
		return CSS_NOMEM;

	s->bin = UINT32_MAX;
	*result = s;

	return CSS_OK;
}

/**
 * Destroy a computed style
 *
 * \param style  Style to destroy
 * \return CSS_OK on success, appropriate error otherwise
 */
css_error css_computed_style_destroy(css_computed_style *style)
{
	if (style == NULL)
		return CSS_BADPARM;

	if (style->count > 1) {
		style->count--;
		return CSS_OK;

	} else if (style->count == 1) {
		css__arena_remove_style(style);
	}

	if (style->counter_increment != NULL) {
		css_computed_counter *c;

		for (c = style->counter_increment; c->name != NULL; c++) {
			lwc_string_unref(c->name);
		}

		free(style->counter_increment);
	}

	if (style->counter_reset != NULL) {
		css_computed_counter *c;

		for (c = style->counter_reset; c->name != NULL; c++) {
			lwc_string_unref(c->name);
		}

		free(style->counter_reset);
	}

	if (style->cursor != NULL) {
		lwc_string **s;

		for (s = style->cursor; *s != NULL; s++) {
			lwc_string_unref(*s);
		}

		free(style->cursor);
	}

	if (style->content != NULL) {
		css_computed_content_item *c;

		for (c = style->content;
				c->type != CSS_COMPUTED_CONTENT_NONE;
				c++) {
			switch (c->type) {
			case CSS_COMPUTED_CONTENT_STRING:
				lwc_string_unref(c->data.string);
				break;
			case CSS_COMPUTED_CONTENT_URI:
				lwc_string_unref(c->data.uri);
				break;
			case CSS_COMPUTED_CONTENT_ATTR:
				lwc_string_unref(c->data.attr);
				break;
			case CSS_COMPUTED_CONTENT_COUNTER:
				lwc_string_unref(c->data.counter.name);
				break;
			case CSS_COMPUTED_CONTENT_COUNTERS:
				lwc_string_unref(c->data.counters.name);
				lwc_string_unref(c->data.counters.sep);
				break;
			default:
				break;
			}
		}

		free(style->content);
	}

	if (style->font_family != NULL) {
		lwc_string **s;

		for (s = style->font_family; *s != NULL; s++) {
			lwc_string_unref(*s);
		}

		free(style->font_family);
	}

	if (style->quotes != NULL) {
		lwc_string **s;

		for (s = style->quotes; *s != NULL; s++) {
			lwc_string_unref(*s);
		}

		free(style->quotes);
	}

	if (style->i.list_style_image != NULL)
		lwc_string_unref(style->i.list_style_image);

	if (style->i.background_image != NULL)
		lwc_string_unref(style->i.background_image);

	if (style->i.border_image_source != NULL)
		lwc_string_unref(style->i.border_image_source);

    if (style->i.grid_template_columns != NULL)
    {
        free(style->i.grid_template_columns);
        free(style->i.grid_template_columns_unit);
    }

    if (style->i.grid_template_rows != NULL)
    {
        free(style->i.grid_template_rows);
        free(style->i.grid_template_rows_unit);
    }

    free(style->i.stroke_dasharray);
    free(style->i.stroke_dasharray_unit);

	if (style->box_shadow != NULL) {
		free(style->box_shadow);
	}
	free(style->border_radii);
	free(style->text_shadows);
	if (style->transforms != NULL) {
		free(style->transforms);
	}

	if (style->custom_properties != NULL) {
		for (uint32_t i = 0; i < style->custom_property_count; i++) {
			css_computed_custom_property_item *it = &style->custom_properties[i];
			if (it->name != NULL) {
				lwc_string_unref(it->name);
			}
			if (it->value != NULL) {
				lwc_string_unref(it->value);
			}
		}
		free(style->custom_properties);
	}

	if (style->var_refs != NULL) {
		for (uint32_t i = 0; i < style->var_ref_count; i++) {
			css_computed_var_ref_item *it = &style->var_refs[i];
			if (it->property_name != NULL) {
				lwc_string_unref(it->property_name);
			}
			if (it->value != NULL) {
				lwc_string_unref(it->value);
			}
		}
		free(style->var_refs);
	}

	if (style->prop_specificity_map != NULL) {
		free(style->prop_specificity_map);
		style->prop_specificity_map = NULL;
		style->prop_specificity_count = 0;
	}

	css__computed_filter_properties_destroy(style);

	if (style->calc_expressions != NULL) {
		for (uint32_t i = 0; i < style->calc_expression_count; i++) {
			if (style->calc_expressions[i] != NULL) {
				css__calc_destroy(style->calc_expressions[i]);
			}
		}
		free(style->calc_expressions);
	}

	css__computed_background_gradients_destroy(style);

	free(style);

	return CSS_OK;
}

/**
 * Populate a blank computed style with Initial values
 *
 * \param style    Computed style to populate
 * \param handler  Dispatch table of handler functions
 * \param pw       Client-specific private data for handler functions
 * \return CSS_OK on success.
 */
css_error css__computed_style_initialise(css_computed_style *style,
		css_select_handler *handler, void *pw)
{
	css_select_state state;
	uint32_t i;
	css_error error;

	if (style == NULL)
		return CSS_BADPARM;

	state.node = NULL;
	state.media = NULL;
	state.results = NULL;
	state.computed = style;
	state.handler = handler;
	state.pw = pw;

	for (i = 0; i < CSS_N_PROPERTIES; i++) {
		/* No need to initialise anything other than the normal
		 * properties -- the others are handled by the accessors */
		if (prop_dispatch[i].inherited == false) {
			error = prop_dispatch[i].initial(&state);
			if (error != CSS_OK)
				return error;
		}
	}

	return CSS_OK;
}

/**
 * Compose two computed styles
 *
 * \param parent             Parent style
 * \param child              Child style
 * \param compute_font_size  Function to compute an absolute font size
 * \param pw                 Client data for compute_font_size
 * \param result             Updated to point to new composed style
 *                           Ownership passed to client.
 * \return CSS_OK on success, appropriate error otherwise.
 *
 * \pre \a parent is a fully composed style (thus has no inherited properties)
 */
css_error css_computed_style_compose(
		const css_computed_style *restrict parent,
		const css_computed_style *restrict child,
		css_error (*compute_font_size)(void *pw,
			const css_hint *parent, css_hint *size),
		void *pw,
		css_computed_style **restrict result)
{
	css_computed_style *composed;
	css_error error;
	size_t i;

	/* TODO:
	 *   Make this function take a composition context, to allow us
	 *   to avoid the churn of unnecesaraly allocating and freeing
	 *   the memory to compose styles into.
	 */
	error = css__computed_style_create(&composed);
	if (error != CSS_OK) {
		return error;
	}

	/* Iterate through the properties */
	for (i = 0; i < CSS_N_PROPERTIES; i++) {
		/* Compose the property */
		error = prop_dispatch[i].compose(parent, child, composed);
		if (error != CSS_OK)
			break;
	}

	if (error != CSS_OK) {
		css_computed_style_destroy(composed);
		return error;
	}

	/* The per-property compose handlers above only carry the type, length
	 * and unit bits; they do not move the calc() expression trees. When a
	 * property's value is calc() (unit == CSS_UNIT_CALC), the actual tree
	 * is stored in the source's calc_expressions at the index found in the
	 * scalar's length field (the computed-local monotonic calc_index).
	 *
	 * Remap loop: for each length-based property, determine the source
	 * (child first, then parent), check if the value is CSS_UNIT_CALC,
	 * deep copy the tree, allocate a new index in composed, and write
	 * the new index back to the composed scalar. */
	{
		/* Helper: getter/setter pair for a property that can hold calc().
		 * The getter returns (type, length, unit) from a style.
		 * The setter writes (type, length, unit) to a style. */
		typedef struct {
			uint8_t (*getter)(const css_computed_style *,
					css_fixed *, css_unit *);
			css_error (*setter)(css_computed_style *,
					uint8_t, css_fixed, css_unit);
		} calc_prop_pair;

		static const calc_prop_pair calc_dispatch[] = {
			{ get_border_top_width,           set_border_top_width },
			{ get_border_right_width,         set_border_right_width },
			{ get_border_bottom_width,        set_border_bottom_width },
			{ get_border_left_width,          set_border_left_width },
			{ get_bottom,                     set_bottom },
			{ get_column_gap,                 set_column_gap },
			{ get_column_rule_width,          set_column_rule_width },
			{ get_column_width,               set_column_width },
			{ get_font_size,                  set_font_size },
			{ get_flex_basis,                 set_flex_basis },
			{ get_grid_column_end,            set_grid_column_end },
			{ get_grid_column_start,          set_grid_column_start },
			{ get_grid_row_end,               set_grid_row_end },
			{ get_grid_row_start,             set_grid_row_start },
			{ get_height,                     set_height },
			{ get_left,                       set_left },
			{ get_letter_spacing,             set_letter_spacing },
			{ get_margin_top,                 set_margin_top },
			{ get_margin_right,               set_margin_right },
			{ get_margin_bottom,              set_margin_bottom },
			{ get_margin_left,                set_margin_left },
			{ get_max_height,                 set_max_height },
			{ get_max_width,                  set_max_width },
			{ get_min_height,                 set_min_height },
			{ get_min_width,                  set_min_width },
			{ get_outline_width,              set_outline_width },
			{ get_padding_top,                set_padding_top },
			{ get_padding_right,              set_padding_right },
			{ get_padding_bottom,             set_padding_bottom },
			{ get_padding_left,               set_padding_left },
			{ get_right,                      set_right },
			{ get_row_gap,                    set_row_gap },
			{ get_stroke_dashoffset,          set_stroke_dashoffset },
			{ get_stroke_width,               set_stroke_width },
			{ get_text_indent,                set_text_indent },
			{ get_top,                        set_top },
			{ get_width,                      set_width },
			{ get_word_spacing,               set_word_spacing },
		};
		const uint32_t n_calc_props = sizeof(calc_dispatch) /
				sizeof(calc_dispatch[0]);

		for (uint32_t p = 0; p < n_calc_props; p++) {
			const css_computed_style *src = NULL;
			css_fixed comp_length;
			css_unit comp_unit;

			/* Read from composed: the compose callback has already
			 * resolved inheritance correctly (non-inherited properties
			 * get initial values, inherited ones get parent's value).
			 * Only remap if the callback decided the value is calc(). */
			uint8_t comp_type =
				calc_dispatch[p].getter(composed,
					&comp_length, &comp_unit);
			if (comp_unit != CSS_UNIT_CALC) {
					continue;
			}

			/* Find the original calc tree: child first, then parent.
			 * The index in composed may refer to the original style's
			 * calc_expressions (parent or child), so we need to find
			 * which one owns the tree to deep-copy from. */
			uint32_t old_idx;
			if (child != NULL) {
				css_fixed ch_len;
				css_unit ch_unit;
				(void)calc_dispatch[p].getter(child,
						&ch_len, &ch_unit);
				if (ch_unit == CSS_UNIT_CALC) {
					src = child;
					old_idx = (uint32_t)ch_len;
				}
			}
			if (src == NULL && parent != NULL) {
				css_fixed pa_len;
				css_unit pa_unit;
				(void)calc_dispatch[p].getter(parent,
						&pa_len, &pa_unit);
				if (pa_unit == CSS_UNIT_CALC) {
					src = parent;
					old_idx = (uint32_t)pa_len;
				}
			}
			if (src == NULL) {
				/* composed has CSS_UNIT_CALC but no source tree found.
				 * Reset to safe default (0px) to avoid stale index. */
				calc_dispatch[p].setter(composed, comp_type,
						0, CSS_UNIT_PX);
				continue;
			}

			/* Guard: validate the old calc_index */
			if (old_idx >= src->calc_expression_count ||
					src->calc_expressions[old_idx] == NULL) {
				/* Source has no valid calc tree; reset composed. */
				calc_dispatch[p].setter(composed, comp_type,
						0, CSS_UNIT_PX);
				continue;
			}

			/* Deep copy the tree */
			css_calc_node *copy = css__calc_deep_copy(
					src->calc_expressions[old_idx]);
			if (copy == NULL)
				continue;

			/* Allocate a new monotonic index in composed.
			 * realloc(NULL, n) acts as malloc(n) on first call.
			 * Slots are compact (0, 1, 2, ...) with no gaps. */
			uint32_t Kc = composed->calc_expression_count;
			uint32_t new_count = Kc + 1;
			css_calc_node **new_arr = realloc(
					composed->calc_expressions,
					new_count * sizeof(css_calc_node *));
			if (new_arr == NULL) {
				css__calc_destroy(copy);
				css_computed_style_destroy(composed);
				return CSS_NOMEM;
			}
			new_arr[Kc] = NULL;
			composed->calc_expressions = new_arr;
			composed->calc_expression_count = new_count;
			composed->calc_expressions[Kc] = copy;

			/* Rewrite the composed scalar with the new computed-local
			 * calc_index, keeping the type and unit that the compose
			 * callback set. */
			calc_dispatch[p].setter(composed,
					comp_type,
					(css_fixed)Kc,
					comp_unit);
		}

		typedef struct {
			uint8_t (*getter)(const css_computed_style *, css_fixed *, css_unit *,
					css_fixed *, css_unit *);
			css_error (*setter)(css_computed_style *, uint8_t, css_fixed,
					css_unit, css_fixed, css_unit);
		} calc_radius_pair;
		static const calc_radius_pair radius_dispatch[] = {
			{ get_border_top_left_radius, set_border_top_left_radius },
			{ get_border_top_right_radius, set_border_top_right_radius },
			{ get_border_bottom_right_radius, set_border_bottom_right_radius },
			{ get_border_bottom_left_radius, set_border_bottom_left_radius }
		};
		for (uint32_t p=0; p<4; p++) {
			css_fixed x,y; css_unit xu,yu;
			uint8_t type=radius_dispatch[p].getter(composed,&x,&xu,&y,&yu);
			for (uint32_t axis=0; axis<2; axis++) {
				css_unit unit=axis?yu:xu; css_fixed old=axis?y:x;
				if(unit!=CSS_UNIT_CALC) continue;
				const css_computed_style *src=NULL; css_fixed sx,sy; css_unit sxu,syu;
				if(child){radius_dispatch[p].getter(child,&sx,&sxu,&sy,&syu);if((axis?syu:sxu)==CSS_UNIT_CALC){src=child;old=axis?sy:sx;}}
				if(!src&&parent){radius_dispatch[p].getter(parent,&sx,&sxu,&sy,&syu);if((axis?syu:sxu)==CSS_UNIT_CALC){src=parent;old=axis?sy:sx;}}
				if(!src||(uint32_t)old>=src->calc_expression_count||!src->calc_expressions[(uint32_t)old]) { if(axis){y=0;yu=CSS_UNIT_PX;}else{x=0;xu=CSS_UNIT_PX;} continue; }
				css_calc_node *copy=css__calc_deep_copy(src->calc_expressions[(uint32_t)old]);
				if(!copy){css_computed_style_destroy(composed);return CSS_NOMEM;}
				uint32_t idx=composed->calc_expression_count;
				css_calc_node **arr=realloc(composed->calc_expressions,(idx+1)*sizeof(*arr));
				if(!arr){css__calc_destroy(copy);css_computed_style_destroy(composed);return CSS_NOMEM;}
				composed->calc_expressions=arr;arr[idx]=copy;composed->calc_expression_count++;
				if(axis)y=(css_fixed)idx;else x=(css_fixed)idx;
			}
			radius_dispatch[p].setter(composed,type,x,xu,y,yu);
		}
	}

	if (parent != NULL || child != NULL) {
		uint32_t out_count = 0;
		css_computed_custom_property_item *out = NULL;

		if (parent != NULL && parent->custom_properties != NULL) {
			for (uint32_t pi = 0; pi < parent->custom_property_count; pi++) {
				const css_computed_custom_property_item *p =
						&parent->custom_properties[pi];
				if (p->name == NULL || p->value == NULL) {
					continue;
				}

				css_computed_custom_property_item *tmp = realloc(
						out, (out_count + 1) * sizeof(*out));
				if (tmp == NULL) {
					for (uint32_t j = 0; j < out_count; j++) {
						lwc_string_unref(out[j].name);
						lwc_string_unref(out[j].value);
					}
					free(out);
					css_computed_style_destroy(composed);
					return CSS_NOMEM;
				}
				out = tmp;

				out[out_count].name = lwc_string_ref(p->name);
				out[out_count].value = lwc_string_ref(p->value);
				out[out_count].specificity = p->specificity;
				out[out_count].origin = p->origin;
				out[out_count].important = p->important;
				out_count++;
			}
		}

		if (child != NULL && child->custom_properties != NULL) {
			for (uint32_t ci = 0; ci < child->custom_property_count; ci++) {
				const css_computed_custom_property_item *c =
						&child->custom_properties[ci];
				if (c->name == NULL) {
					continue;
				}

				int found = -1;
				for (uint32_t j = 0; j < out_count; j++) {
					bool match = false;
					if (lwc_string_isequal(out[j].name, c->name, &match) ==
									lwc_error_ok && match) {
						found = (int) j;
						break;
					}
				}

				if (c->value == NULL) {
					if (found >= 0) {
						lwc_string_unref(out[found].name);
						lwc_string_unref(out[found].value);

						for (uint32_t j = (uint32_t) found + 1; j < out_count; j++) {
							out[j - 1] = out[j];
						}
						out_count--;
					}
					continue;
				}

				if (found >= 0) {
					lwc_string_unref(out[found].value);
					out[found].value = lwc_string_ref(c->value);
				} else {
					css_computed_custom_property_item *tmp = realloc(
							out, (out_count + 1) * sizeof(*out));
					if (tmp == NULL) {
						for (uint32_t j = 0; j < out_count; j++) {
							lwc_string_unref(out[j].name);
							lwc_string_unref(out[j].value);
						}
						free(out);
						css_computed_style_destroy(composed);
						return CSS_NOMEM;
					}
					out = tmp;

					out[out_count].name = lwc_string_ref(c->name);
					out[out_count].value = lwc_string_ref(c->value);
					out[out_count].specificity = c->specificity;
					out[out_count].origin = c->origin;
					out[out_count].important = c->important;
					out_count++;
				}
			}
		}

		composed->custom_property_count = out_count;
		composed->custom_properties = out;
	}

	if (child != NULL && child->var_refs != NULL && child->var_ref_count > 0) {
		css_computed_var_ref_item *vr_out = calloc(
				child->var_ref_count, sizeof(*vr_out));
		if (vr_out == NULL) {
			css_computed_style_destroy(composed);
			return CSS_NOMEM;
		}

		for (uint32_t ci = 0; ci < child->var_ref_count; ci++) {
			const css_computed_var_ref_item *c = &child->var_refs[ci];
			if (c->property_name != NULL) {
				vr_out[ci].property_name = lwc_string_ref(c->property_name);
			}
			if (c->value != NULL) {
				vr_out[ci].value = lwc_string_ref(c->value);
			}
			vr_out[ci].property_index = c->property_index;
			vr_out[ci].specificity = c->specificity;
			vr_out[ci].important = c->important;
			vr_out[ci].origin = c->origin;
		}

		composed->var_ref_count = child->var_ref_count;
		composed->var_refs = vr_out;

		/* Copy specificity map from cascade result */
		if (child->prop_specificity_map != NULL &&
		    child->prop_specificity_count > 0) {
			composed->prop_specificity_map = malloc(
				child->prop_specificity_count *
				sizeof(css_computed_prop_specificity));
			if (composed->prop_specificity_map != NULL) {
				memcpy(composed->prop_specificity_map,
					child->prop_specificity_map,
					child->prop_specificity_count *
					sizeof(css_computed_prop_specificity));
				composed->prop_specificity_count =
					child->prop_specificity_count;
			}
		}
	}

	error = css__resolve_var_refs_atomic(&composed);
	if (error != CSS_OK) {
		css_computed_style_destroy(composed);
		return error;
	}

		error = css__compute_absolute_values(parent, composed,
				compute_font_size, pw);	if (error != CSS_OK) {
		css_computed_style_destroy(composed);
		return error;
	}

	*result = composed;
	return css__arena_intern_style(result);
}

/******************************************************************************
 * Property accessors                                                         *
 ******************************************************************************/


uint8_t css_computed_letter_spacing(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_letter_spacing(style, length, unit);
}

uint8_t css_computed_outline_color(const css_computed_style *style,
		css_color *color)
{
	return get_outline_color(style, color);
}

uint8_t css_computed_outline_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	/* This property is in the uncommon block, so we need to handle
	 * absolute value calculation for initial value (medium) here. */
	if (get_outline_width(style, length, unit) == CSS_BORDER_WIDTH_MEDIUM) {
		*length = INTTOFIX(2);
		*unit = CSS_UNIT_PX;
	}

	return CSS_BORDER_WIDTH_WIDTH;
}

uint8_t css_computed_border_spacing(const css_computed_style *style,
		css_fixed *hlength, css_unit *hunit,
		css_fixed *vlength, css_unit *vunit)
{
	return get_border_spacing(style, hlength, hunit, vlength, vunit);
}

uint8_t css_computed_word_spacing(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_word_spacing(style, length, unit);
}

uint8_t css_computed_writing_mode(const css_computed_style *style)
{
	return get_writing_mode(style);
}

uint8_t css_computed_counter_increment(const css_computed_style *style,
		const css_computed_counter **counters)
{
	return get_counter_increment(style, counters);
}

uint8_t css_computed_counter_reset(const css_computed_style *style,
		const css_computed_counter **counters)
{
	return get_counter_reset(style, counters);
}

uint8_t css_computed_cursor(const css_computed_style *style,
		lwc_string ***urls)
{
	return get_cursor(style, urls);
}

uint8_t css_computed_clip(const css_computed_style *style,
		css_computed_clip_rect *rect)
{
	return get_clip(style, rect);
}

uint8_t css_computed_content(const css_computed_style *style,
		const css_computed_content_item **content)
{
	return get_content(style, content);
}

uint8_t css_computed_vertical_align(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_vertical_align(style, length, unit);
}

uint8_t css_computed_font_size(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_font_size(style, length, unit);
}

uint8_t css_computed_border_top_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_border_top_width(style, length, unit);
}

uint8_t css_computed_border_right_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_border_right_width(style, length, unit);
}

uint8_t css_computed_border_bottom_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_border_bottom_width(style, length, unit);
}

uint8_t css_computed_border_left_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_border_left_width(style, length, unit);
}

uint8_t css_computed_background_image(const css_computed_style *style,
		lwc_string **url)
{
	return get_background_image(style, url);
}

uint8_t css_computed_background_clip(const css_computed_style *style)
{
	return get_background_clip(style);
}

uint8_t css_computed_background_origin(const css_computed_style *style)
{
	return get_background_origin(style);
}

uint8_t css_computed_color(const css_computed_style *style,
		css_color *color)
{
	return get_color(style, color);
}

uint8_t css_computed_list_style_image(const css_computed_style *style,
		lwc_string **url)
{
	return get_list_style_image(style, url);
}

uint8_t css_computed_quotes(const css_computed_style *style,
		lwc_string ***quotes)
{
	return get_quotes(style, quotes);
}

uint8_t css_computed_top(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint8_t position = css_computed_position(style);
	uint8_t top = get_top(style, length, unit);

	/* Fix up, based on computed position */
	if (position == CSS_POSITION_STATIC) {
		/* Static -> auto */
		top = CSS_TOP_AUTO;
	} else if (position == CSS_POSITION_RELATIVE) {
		/* Relative -> follow $9.4.3 */
		uint8_t bottom = get_bottom_bits(style);

		if (top == CSS_TOP_AUTO && (bottom & 0x3) == CSS_BOTTOM_AUTO) {
			/* Both auto => 0px */
			*length = 0;
			*unit = CSS_UNIT_PX;
		} else if (top == CSS_TOP_AUTO) {
			/* Top is auto => -bottom */
			*length = -style->i.bottom;
			*unit = (css_unit) (bottom >> 2);
		}

		top = CSS_TOP_SET;
	}

	return top;
}

uint8_t css_computed_right(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint8_t position = css_computed_position(style);
	uint8_t right = get_right(style, length, unit);

	/* Fix up, based on computed position */
	if (position == CSS_POSITION_STATIC) {
		/* Static -> auto */
		right = CSS_RIGHT_AUTO;
	} else if (position == CSS_POSITION_RELATIVE) {
		/* Relative -> follow $9.4.3 */
		uint8_t left = get_left_bits(style);

		if (right == CSS_RIGHT_AUTO && (left & 0x3) == CSS_LEFT_AUTO) {
			/* Both auto => 0px */
			*length = 0;
			*unit = CSS_UNIT_PX;
		} else if (right == CSS_RIGHT_AUTO) {
			/* Right is auto => -left */
			*length = -style->i.left;
			*unit = (css_unit) (left >> 2);
		} else {
			/** \todo Consider containing block's direction
			 * if overconstrained */
		}

		right = CSS_RIGHT_SET;
	}

	return right;
}

uint8_t css_computed_bottom(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint8_t position = css_computed_position(style);
	uint8_t bottom = get_bottom(style, length, unit);

	/* Fix up, based on computed position */
	if (position == CSS_POSITION_STATIC) {
		/* Static -> auto */
		bottom = CSS_BOTTOM_AUTO;
	} else if (position == CSS_POSITION_RELATIVE) {
		/* Relative -> follow $9.4.3 */
		uint8_t top = get_top_bits(style);

		if (bottom == CSS_BOTTOM_AUTO && (top & 0x3) == CSS_TOP_AUTO) {
			/* Both auto => 0px */
			*length = 0;
			*unit = CSS_UNIT_PX;
		} else if (bottom == CSS_BOTTOM_AUTO ||
				(top & 0x3) != CSS_TOP_AUTO) {
			/* Bottom is auto or top is not auto => -top */
			*length = -style->i.top;
			*unit = (css_unit) (top >> 2);
		}

		bottom = CSS_BOTTOM_SET;
	}

	return bottom;
}

uint8_t css_computed_left(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint8_t position = css_computed_position(style);
	uint8_t left = get_left(style, length, unit);

	/* Fix up, based on computed position */
	if (position == CSS_POSITION_STATIC) {
		/* Static -> auto */
		left = CSS_LEFT_AUTO;
	} else if (position == CSS_POSITION_RELATIVE) {
		/* Relative -> follow $9.4.3 */
		uint8_t right = get_right_bits(style);

		if (left == CSS_LEFT_AUTO && (right & 0x3) == CSS_RIGHT_AUTO) {
			/* Both auto => 0px */
			*length = 0;
			*unit = CSS_UNIT_PX;
		} else if (left == CSS_LEFT_AUTO) {
			/* Left is auto => -right */
			*length = -style->i.right;
			*unit = (css_unit) (right >> 2);
		} else {
			/** \todo Consider containing block's direction
			 * if overconstrained */
		}

		left = CSS_LEFT_SET;
	}

	return left;
}

uint8_t css_computed_border_top_color(const css_computed_style *style,
		css_color *color)
{
	return get_border_top_color(style, color);
}

uint8_t css_computed_border_right_color(const css_computed_style *style,
		css_color *color)
{
	return get_border_right_color(style, color);
}

uint8_t css_computed_border_bottom_color(const css_computed_style *style,
		css_color *color)
{
	return get_border_bottom_color(style, color);
}

uint8_t css_computed_border_left_color(const css_computed_style *style,
		css_color *color)
{
	return get_border_left_color(style, color);
}

uint8_t css_computed_box_sizing(const css_computed_style *style)
{
	return get_box_sizing(style);
}

uint8_t css_computed_aspect_ratio(const css_computed_style *style,
		css_fixed *numerator, css_fixed *denominator)
{
	return get_aspect_ratio(style, numerator, denominator);
}

uint8_t css_computed_height(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_height(style, length, unit);
}

uint8_t css_computed_line_height(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_line_height(style, length, unit);
}

uint8_t css_computed_background_color(const css_computed_style *style,
		css_color *color)
{
	return get_background_color(style, color);
}

uint8_t css_computed_z_index(const css_computed_style *style,
		int32_t *z_index)
{
	css_fixed tmp;
	uint8_t v = get_z_index(style, &tmp);
	*z_index = FIXTOINT(tmp);
	return v;
}

uint8_t css_computed_margin_top(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_margin_top(style, length, unit);
}

uint8_t css_computed_margin_right(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_margin_right(style, length, unit);
}

uint8_t css_computed_margin_bottom(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_margin_bottom(style, length, unit);
}

uint8_t css_computed_margin_left(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_margin_left(style, length, unit);
}

uint8_t css_computed_background_attachment(const css_computed_style *style)
{
	return get_background_attachment(style);
}

uint8_t css_computed_border_image_source(const css_computed_style *style,
		lwc_string **url)
{
	return get_border_image_source(style, url);
}

uint8_t css_computed_border_image_repeat(const css_computed_style *style,
		uint8_t *horizontal, uint8_t *vertical)
{
	return get_border_image_repeat(style, horizontal, vertical);
}

uint8_t css_computed_border_image_slice(const css_computed_style *style,
		css_computed_border_image_slice_data *slice)
{
	return get_border_image_slice(style, slice);
}

uint8_t css_computed_border_image_width(const css_computed_style *style,
		css_computed_border_image_width_data *width)
{
	return get_border_image_width(style, width);
}

uint8_t css_computed_border_image_outset(const css_computed_style *style,
		css_computed_border_image_outset_data *outset)
{
	return get_border_image_outset(style, outset);
}

uint8_t css_computed_border_collapse(const css_computed_style *style)
{
	return get_border_collapse(style);
}

uint8_t css_computed_caption_side(const css_computed_style *style)
{
	return get_caption_side(style);
}

uint8_t css_computed_direction(const css_computed_style *style)
{
	return get_direction(style);
}

uint8_t css_computed_max_height(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_max_height(style, length, unit);
}

uint8_t css_computed_max_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_max_width(style, length, unit);
}

uint8_t css_computed_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_width(style, length, unit);
}

uint8_t css_computed_empty_cells(const css_computed_style *style)
{
	return get_empty_cells(style);
}

uint8_t css_computed_float(const css_computed_style *style)
{
	uint8_t position = css_computed_position(style);
	uint8_t value = get_float(style);

	/* Fix up as per $9.7:2 */
	if (position == CSS_POSITION_ABSOLUTE ||
			position == CSS_POSITION_FIXED)
		return CSS_FLOAT_NONE;

	return value;
}

uint8_t css_computed_font_style(const css_computed_style *style)
{
	return get_font_style(style);
}

uint8_t css_computed_min_height(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint8_t min_height = get_min_height(style, length, unit);

	if (min_height == CSS_MIN_HEIGHT_AUTO) {
		uint8_t display = get_display(style);

		if (display != CSS_DISPLAY_FLEX &&
				display != CSS_DISPLAY_INLINE_FLEX) {
			min_height = CSS_MIN_HEIGHT_SET;
			*length = 0;
			*unit = CSS_UNIT_PX;
		}
	}

	return min_height;
}

uint8_t css_computed_min_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint8_t min_width = get_min_width(style, length, unit);

	if (min_width == CSS_MIN_WIDTH_AUTO) {
		uint8_t display = get_display(style);

		if (display != CSS_DISPLAY_FLEX &&
				display != CSS_DISPLAY_INLINE_FLEX) {
			min_width = CSS_MIN_WIDTH_SET;
			*length = 0;
			*unit = CSS_UNIT_PX;
		}
	}

	return min_width;
}

uint8_t css_computed_background_repeat(const css_computed_style *style)
{
	return get_background_repeat(style);
}

uint8_t css_computed_clear(const css_computed_style *style)
{
	return get_clear(style);
}

uint8_t css_computed_padding_top(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_padding_top(style, length, unit);
}

uint8_t css_computed_padding_right(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_padding_right(style, length, unit);
}

uint8_t css_computed_padding_bottom(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_padding_bottom(style, length, unit);
}

uint8_t css_computed_padding_left(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_padding_left(style, length, unit);
}

uint8_t css_computed_overflow_x(const css_computed_style *style)
{
	return get_overflow_x(style);
}

uint8_t css_computed_overflow_y(const css_computed_style *style)
{
	return get_overflow_y(style);
}

uint8_t css_computed_position(const css_computed_style *style)
{
	return get_position(style);
}

uint8_t css_computed_opacity(const css_computed_style *style,
		css_fixed *opacity)
{
	return get_opacity(style, opacity);
}

uint8_t css_computed_text_transform(const css_computed_style *style)
{
	return get_text_transform(style);
}

uint8_t css_computed_text_indent(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_text_indent(style, length, unit);
}

uint8_t css_computed_text_overflow(const css_computed_style *style,
		lwc_string **string)
{
	return get_text_overflow(style, string);
}

uint8_t css_computed_white_space(const css_computed_style *style)
{
	return get_white_space(style);
}

uint8_t css_computed_background_position(const css_computed_style *style,
		css_fixed *hlength, css_unit *hunit,
		css_fixed *vlength, css_unit *vunit)
{
	return get_background_position(style, hlength, hunit, vlength, vunit);
}

uint8_t css_computed_break_after(const css_computed_style *style)
{
	return get_break_after(style);
}

uint8_t css_computed_break_before(const css_computed_style *style)
{
	return get_break_before(style);
}

uint8_t css_computed_break_inside(const css_computed_style *style)
{
	return get_break_inside(style);
}

uint8_t css_computed_column_count(const css_computed_style *style,
		int32_t *column_count)
{
	css_fixed tmp;
	uint8_t v = get_column_count(style, &tmp);
	*column_count = FIXTOINT(tmp);
	return v;
}

uint8_t css_computed_column_fill(const css_computed_style *style)
{
	return get_column_fill(style);
}

uint8_t css_computed_column_gap(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_column_gap(style, length, unit);
}

uint8_t css_computed_row_gap(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_row_gap(style, length, unit);
}

uint8_t css_computed_column_rule_color(const css_computed_style *style,
		css_color *color)
{
	/* This property is in the uncommon block, so we need to handle
	 * absolute value calculation for initial value (currentColor) here. */
	if (get_column_rule_color(style, color) ==
			CSS_COLUMN_RULE_COLOR_CURRENT_COLOR) {
		css_computed_color(style, color);
	}
	return CSS_COLUMN_RULE_COLOR_COLOR;
}

uint8_t css_computed_column_rule_style(const css_computed_style *style)
{
	return get_column_rule_style(style);
}

uint8_t css_computed_column_rule_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	/* This property is in the uncommon block, so we need to handle
	 * absolute value calculation for initial value (medium) here. */
	if (get_column_rule_width(style, length, unit) ==
			CSS_BORDER_WIDTH_MEDIUM) {
		*length = INTTOFIX(2);
		*unit = CSS_UNIT_PX;
	}

	return CSS_BORDER_WIDTH_WIDTH;
}

uint8_t css_computed_column_span(const css_computed_style *style)
{
	return get_column_span(style);
}

uint8_t css_computed_column_width(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_column_width(style, length, unit);
}

uint8_t css_computed_display(const css_computed_style *style,
		bool root)
{
	uint8_t position = css_computed_position(style);
	uint8_t display = get_display(style);

	/* Return computed display as per $9.7 */

	if (display == CSS_DISPLAY_NONE)
		return display; /* 1. */

	if ((position == CSS_POSITION_ABSOLUTE ||
			position == CSS_POSITION_FIXED) /* 2. */ ||
			css_computed_float(style) != CSS_FLOAT_NONE /* 3. */ ||
			root /* 4. */) {
		if (display == CSS_DISPLAY_INLINE_TABLE) {
			return CSS_DISPLAY_TABLE;
		} else if (display == CSS_DISPLAY_INLINE_FLEX) {
			return CSS_DISPLAY_FLEX;
		} else if (display == CSS_DISPLAY_INLINE ||
				display == CSS_DISPLAY_RUN_IN ||
				display == CSS_DISPLAY_TABLE_ROW_GROUP ||
				display == CSS_DISPLAY_TABLE_COLUMN ||
				display == CSS_DISPLAY_TABLE_COLUMN_GROUP ||
				display == CSS_DISPLAY_TABLE_HEADER_GROUP ||
				display == CSS_DISPLAY_TABLE_FOOTER_GROUP ||
				display == CSS_DISPLAY_TABLE_ROW ||
				display == CSS_DISPLAY_TABLE_CELL ||
				display == CSS_DISPLAY_TABLE_CAPTION ||
				display == CSS_DISPLAY_INLINE_BLOCK) {
			return CSS_DISPLAY_BLOCK;
		}
	}

	/* 5. */
	return display;
}

uint8_t css_computed_display_static(const css_computed_style *style)
{
	return get_display(style);
}

uint8_t css_computed_font_variant(const css_computed_style *style)
{
	return get_font_variant(style);
}

uint8_t css_computed_text_decoration(const css_computed_style *style)
{
	return get_text_decoration(style);
}

uint8_t css_computed_font_family(const css_computed_style *style,
		lwc_string ***names)
{
	return get_font_family(style, names);
}

uint8_t css_computed_border_top_style(const css_computed_style *style)
{
	return get_border_top_style(style);
}

uint8_t css_computed_border_right_style(const css_computed_style *style)
{
	return get_border_right_style(style);
}

uint8_t css_computed_border_bottom_style(const css_computed_style *style)
{
	return get_border_bottom_style(style);
}

uint8_t css_computed_border_left_style(const css_computed_style *style)
{
	return get_border_left_style(style);
}

uint8_t css_computed_font_weight(const css_computed_style *style)
{
	return get_font_weight(style);
}

uint8_t css_computed_list_style_type(const css_computed_style *style)
{
	return get_list_style_type(style);
}

uint8_t css_computed_outline_style(const css_computed_style *style)
{
	return get_outline_style(style);
}

uint8_t css_computed_table_layout(const css_computed_style *style)
{
	return get_table_layout(style);
}

uint8_t css_computed_unicode_bidi(const css_computed_style *style)
{
	return get_unicode_bidi(style);
}

uint8_t css_computed_visibility(const css_computed_style *style)
{
	return get_visibility(style);
}

uint8_t css_computed_list_style_position(const css_computed_style *style)
{
	return get_list_style_position(style);
}

uint8_t css_computed_text_align(const css_computed_style *style)
{
	return get_text_align(style);
}

uint8_t css_computed_page_break_after(const css_computed_style *style)
{
	return get_page_break_after(style);
}

uint8_t css_computed_page_break_before(const css_computed_style *style)
{
	return get_page_break_before(style);
}

uint8_t css_computed_page_break_inside(const css_computed_style *style)
{
	return get_page_break_inside(style);
}

uint8_t css_computed_orphans(const css_computed_style *style,
		int32_t *orphans)
{
	css_fixed tmp;
	uint8_t v = get_orphans(style, &tmp);
	*orphans = FIXTOINT(tmp);
	return v;
}

uint8_t css_computed_widows(const css_computed_style *style,
		int32_t *widows)
{
	css_fixed tmp;
	uint8_t v = get_widows(style, &tmp);
	*widows = FIXTOINT(tmp);
	return v;
}

uint8_t css_computed_align_content(const css_computed_style *style)
{
	return get_align_content(style);
}

uint8_t css_computed_align_items(const css_computed_style *style)
{
	return get_align_items(style);
}

uint8_t css_computed_align_self(const css_computed_style *style)
{
	return get_align_self(style);
}

uint8_t css_computed_flex_basis(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_flex_basis(style, length, unit);
}

uint8_t css_computed_flex_direction(const css_computed_style *style)
{
	return get_flex_direction(style);
}

uint8_t css_computed_flex_grow(const css_computed_style *style,
		css_fixed *number)
{
	return get_flex_grow(style, number);
}

uint8_t css_computed_flex_shrink(const css_computed_style *style,
		css_fixed *number)
{
	return get_flex_shrink(style, number);
}

uint8_t css_computed_flex_wrap(const css_computed_style *style)
{
	return get_flex_wrap(style);
}

uint8_t css_computed_justify_content(const css_computed_style *style)
{
	return get_justify_content(style);
}

uint8_t css_computed_order(const css_computed_style *style,
		int32_t *order)
{
	css_fixed tmp;
	uint8_t v = get_order(style, &tmp);
	*order = FIXTOINT(tmp);
	return v;
}

/******************************************************************************
 * Library internals                                                          *
 ******************************************************************************/

/**
 * Compute the absolute values of a style
 *
 * \param parent             Parent style, or NULL for tree root
 * \param style              Computed style to process
 * \param compute_font_size  Callback to calculate an absolute font-size
 * \param pw                 Private word for callback
 * \return CSS_OK on success.
 */
css_error css__compute_absolute_values(const css_computed_style *parent,
		css_computed_style *style,
		css_error (*compute_font_size)(void *pw,
			const css_hint *parent, css_hint *size),
		void *pw)
{
	css_hint psize, size, ex_size;
	css_error error;

	/* Ensure font-size is absolute */
	if (parent != NULL) {
		psize.status = get_font_size(parent,
				&psize.data.length.value,
				&psize.data.length.unit);
	}

	size.status = get_font_size(style,
			&size.data.length.value,
			&size.data.length.unit);

	error = compute_font_size(pw, parent != NULL ? &psize : NULL, &size);
	if (error != CSS_OK)
		return error;

	error = set_font_size(style, size.status,
			size.data.length.value,
			size.data.length.unit);
	if (error != CSS_OK)
		return error;

	/* Compute the size of an ex unit */
	ex_size.status = CSS_FONT_SIZE_DIMENSION;
	ex_size.data.length.value = INTTOFIX(1);
	ex_size.data.length.unit = CSS_UNIT_EX;
	error = compute_font_size(pw, &size, &ex_size);
	if (error != CSS_OK)
		return error;

	/* Convert ex size into ems */
	if (size.data.length.value != 0)
		ex_size.data.length.value = FDIV(ex_size.data.length.value,
					size.data.length.value);
	else
		ex_size.data.length.value = 0;
	ex_size.data.length.unit = CSS_UNIT_EM;

	/* Fix up background-position */
	error = compute_absolute_length_pair(style, &ex_size.data.length,
			get_background_position,
			set_background_position);
	if (error != CSS_OK)
		return error;

	/* Fix up background-color */
	error = compute_absolute_color(style,
			get_background_color,
			set_background_color);
	if (error != CSS_OK)
		return error;

	/* Fix up border-{top,right,bottom,left}-color */
	error = compute_border_colors(style);
	if (error != CSS_OK)
		return error;

	/* Fix up border-{top,right,bottom,left}-width */
	error = compute_absolute_border_width(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up border-image width/outset lengths */
	error = compute_absolute_border_image_width(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_border_image_outset(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up sides */
	error = compute_absolute_sides(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up height */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_height, set_height);
	if (error != CSS_OK)
		return error;

	/* Fix up line-height (must be before vertical-align) */
	error = compute_absolute_line_height(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up margins */
	error = compute_absolute_margins(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up max-height */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_max_height, set_max_height);
	if (error != CSS_OK)
		return error;

	/* Fix up max-width */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_max_width, set_max_width);
	if (error != CSS_OK)
		return error;

	/* Fix up min-height */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_min_height, set_min_height);
	if (error != CSS_OK)
		return error;

	/* Fix up min-width */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_min_width, set_min_width);
	if (error != CSS_OK)
		return error;

	/* Fix up padding */
	error = compute_absolute_padding(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up text-indent */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_text_indent, set_text_indent);
	if (error != CSS_OK)
		return error;

	/* Fix up vertical-align */
	error = compute_absolute_vertical_align(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up width */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_width, set_width);
	if (error != CSS_OK)
		return error;

	/* Fix up flex-basis */
	error = compute_absolute_length(style, &ex_size.data.length,
			get_flex_basis, set_flex_basis);
	if (error != CSS_OK)
		return error;

	/* Fix up border-spacing */
	error = compute_absolute_length_pair(style,
			&ex_size.data.length,
			get_border_spacing,
			set_border_spacing);
	if (error != CSS_OK)
		return error;

	/* Fix up clip */
	error = compute_absolute_clip(style, &ex_size.data.length);
	if (error != CSS_OK)
		return error;

	/* Fix up letter-spacing */
	error = compute_absolute_length(style,
			&ex_size.data.length,
			get_letter_spacing,
			set_letter_spacing);
	if (error != CSS_OK)
		return error;

	/* Fix up outline-color */
	error = compute_absolute_color(style,
			get_outline_color,
			set_outline_color);
	if (error != CSS_OK)
		return error;

	/* Fix up outline-width */
	error = compute_absolute_border_side_width(style,
			&ex_size.data.length,
			get_outline_width,
		set_outline_width);
	if (error != CSS_OK)
		return error;

	/* Fix up word-spacing */
	error = compute_absolute_length(style,
			&ex_size.data.length,
			get_word_spacing,
			set_word_spacing);
	if (error != CSS_OK)
		return error;

	/* Fix up column-rule-width */
	error = compute_absolute_border_side_width(style,
			&ex_size.data.length,
			get_column_rule_width,
			set_column_rule_width);
	if (error != CSS_OK)
			return error;

	/* Fix up column-width */
	error = compute_absolute_length(style,
			&ex_size.data.length,
			get_column_width,
			set_column_width);
	if (error != CSS_OK)
			return error;

	/* Fix up column-gap */
	error = compute_absolute_length(style,
			&ex_size.data.length,
			get_column_gap,
			set_column_gap);
	if (error != CSS_OK)
		return error;

	return CSS_OK;
}

/******************************************************************************
 * Absolute value calculators
 ******************************************************************************/

/**
 * Compute colour values, replacing any set to currentColor with
 * the computed value of color.
 *
 * \param style  The style to process
 * \param get    Accessor for colour value
 * \param set    Mutator for colour value
 * \return CSS_OK on success
 */
css_error compute_absolute_color(css_computed_style *style,
		uint8_t (*get)(const css_computed_style *style,
				css_color *color),
		css_error (*set)(css_computed_style *style,
				uint8_t type, css_color color))
{
	css_color color;
	css_error error = CSS_OK;

	if (get(style, &color) == CSS_BACKGROUND_COLOR_CURRENT_COLOR) {
		css_color computed_color;

		css_computed_color(style, &computed_color);

		error = set(style, CSS_BACKGROUND_COLOR_COLOR, computed_color);
	}

	return error;
}

/**
 * Compute border colours, replacing any set to currentColor with
 * the computed value of color.
 *
 * \param style  The style to process
 * \return CSS_OK on success
 */
css_error compute_border_colors(css_computed_style *style)
{
	css_color color, bcol;
	css_error error;

	css_computed_color(style, &color);

	if (get_border_top_color(style, &bcol) == CSS_BORDER_COLOR_CURRENT_COLOR) {
		error = set_border_top_color(style,
				CSS_BORDER_COLOR_COLOR, color);
		if (error != CSS_OK)
			return error;
	}

	if (get_border_right_color(style, &bcol) == CSS_BORDER_COLOR_CURRENT_COLOR) {
		error = set_border_right_color(style,
				CSS_BORDER_COLOR_COLOR, color);
		if (error != CSS_OK)
			return error;
	}

	if (get_border_bottom_color(style, &bcol) == CSS_BORDER_COLOR_CURRENT_COLOR) {
		error = set_border_bottom_color(style,
				CSS_BORDER_COLOR_COLOR, color);
		if (error != CSS_OK)
			return error;
	}

	if (get_border_left_color(style, &bcol) == CSS_BORDER_COLOR_CURRENT_COLOR) {
		error = set_border_left_color(style,
				CSS_BORDER_COLOR_COLOR, color);
		if (error != CSS_OK)
			return error;
	}

	return CSS_OK;
}

/**
 * Compute absolute border widths
 *
 * \param style      Style to process
 * \param ex_size    Ex size in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_border_width(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_error error;

	error = compute_absolute_border_side_width(style, ex_size,
			get_border_top_width,
			set_border_top_width);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_border_side_width(style, ex_size,
			get_border_right_width,
			set_border_right_width);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_border_side_width(style, ex_size,
			get_border_bottom_width,
			set_border_bottom_width);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_border_side_width(style, ex_size,
			get_border_left_width,
			set_border_left_width);
	if (error != CSS_OK)
		return error;

	return CSS_OK;
}

/**
 * Compute an absolute border side width
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \param get        Function to read length
 * \param set        Function to write length
 * \return CSS_OK on success
 */
css_error compute_absolute_border_side_width(css_computed_style *style,
		const css_hint_length *ex_size,
		uint8_t (*get)(const css_computed_style *style,
				css_fixed *len, css_unit *unit),
		css_error (*set)(css_computed_style *style, uint8_t type,
				css_fixed len, css_unit unit))
{
	css_fixed length;
	css_unit unit;

	switch (get(style, &length, &unit)) {
	case CSS_BORDER_WIDTH_THIN:
		length = INTTOFIX(1);
		unit = CSS_UNIT_PX;
		break;
	case CSS_BORDER_WIDTH_MEDIUM:
		length = INTTOFIX(2);
		unit = CSS_UNIT_PX;
		break;
	case CSS_BORDER_WIDTH_THICK:
		length = INTTOFIX(4);
		unit = CSS_UNIT_PX;
		break;
	case CSS_BORDER_WIDTH_WIDTH:
		if (unit == CSS_UNIT_EX) {
			length = FMUL(length, ex_size->value);
			unit = ex_size->unit;
		}
		break;
	default:
		return CSS_INVALID;
	}

	return set(style, CSS_BORDER_WIDTH_WIDTH, length, unit);
}

/**
 * Compute absolute clip
 *
 * \param style      Style to process
 * \param ex_size    Ex size in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_clip(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_computed_clip_rect rect = { 0, 0, 0, 0, CSS_UNIT_PX, CSS_UNIT_PX,
			CSS_UNIT_PX, CSS_UNIT_PX, false, false, false, false };
	css_error error;

	if (get_clip(style, &rect) == CSS_CLIP_RECT) {
		if (rect.top_auto == false) {
			if (rect.tunit == CSS_UNIT_EX) {
				rect.top = FMUL(rect.top, ex_size->value);
				rect.tunit = ex_size->unit;
			}
		}

		if (rect.right_auto == false) {
			if (rect.runit == CSS_UNIT_EX) {
				rect.right = FMUL(rect.right, ex_size->value);
				rect.runit = ex_size->unit;
			}
		}

		if (rect.bottom_auto == false) {
			if (rect.bunit == CSS_UNIT_EX) {
				rect.bottom = FMUL(rect.bottom, ex_size->value);
				rect.bunit = ex_size->unit;
			}
		}

		if (rect.left_auto == false) {
			if (rect.lunit == CSS_UNIT_EX) {
				rect.left = FMUL(rect.left, ex_size->value);
				rect.lunit = ex_size->unit;
			}
		}

		error = set_clip(style, CSS_CLIP_RECT, &rect);
		if (error != CSS_OK)
			return error;
	}

	return CSS_OK;
}

/**
 * Compute absolute line-height
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_line_height(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_fixed length = 0;
	css_unit unit = CSS_UNIT_PX;
	uint8_t type;
	css_error error;

	type = get_line_height(style, &length, &unit);

	if (type == CSS_LINE_HEIGHT_DIMENSION) {
		if (unit == CSS_UNIT_EX) {
			length = FMUL(length, ex_size->value);
			unit = ex_size->unit;
		}

		error = set_line_height(style, type, length, unit);
		if (error != CSS_OK)
			return error;
	}

	return CSS_OK;
}

/**
 * Compute the absolute values of {top,right,bottom,left}
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_sides(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_error error;

	/* Calculate absolute lengths for sides */
	error = compute_absolute_length(style, ex_size,
			get_top, set_top);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_right, set_right);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_bottom, set_bottom);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_left, set_left);
	if (error != CSS_OK)
		return error;

	return CSS_OK;
}

/**
 * Compute absolute margins
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_margins(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_error error;

	error = compute_absolute_length(style, ex_size,
			get_margin_top, set_margin_top);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_margin_right, set_margin_right);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_margin_bottom, set_margin_bottom);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_margin_left, set_margin_left);
	if (error != CSS_OK)
		return error;

	return CSS_OK;
}

/**
 * Compute absolute padding
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_padding(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_error error;

	error = compute_absolute_length(style, ex_size,
			get_padding_top, set_padding_top);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_padding_right, set_padding_right);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_padding_bottom, set_padding_bottom);
	if (error != CSS_OK)
		return error;

	error = compute_absolute_length(style, ex_size,
			get_padding_left, set_padding_left);
	if (error != CSS_OK)
		return error;

	return CSS_OK;
}

/**
 * Compute absolute vertical-align
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \return CSS_OK on success
 */
css_error compute_absolute_vertical_align(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_fixed length = 0;
	css_unit unit = CSS_UNIT_PX;
	uint8_t type;
	css_error error;

	type = get_vertical_align(style, &length, &unit);

	if (type == CSS_VERTICAL_ALIGN_SET) {
		if (unit == CSS_UNIT_EX) {
			length = FMUL(length, ex_size->value);
			unit = ex_size->unit;
		}

		error = set_vertical_align(style, type, length, unit);
		if (error != CSS_OK)
			return error;
	}

	return CSS_OK;
}

static void compute_absolute_border_image_values(
		css_computed_border_image_value *values,
		uint32_t count, uint8_t length_type,
		const css_hint_length *ex_size)
{
	for (uint32_t i = 0; i < count; i++) {
		if (values[i].type == length_type &&
				values[i].unit == CSS_UNIT_EX) {
			values[i].value = FMUL(values[i].value, ex_size->value);
			values[i].unit = ex_size->unit;
		}
	}
}

css_error compute_absolute_border_image_width(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_computed_border_image_width_data width;
	uint8_t type = get_border_image_width(style, &width);

	if (type != CSS_BORDER_IMAGE_WIDTH_SET) {
		return CSS_OK;
	}

	compute_absolute_border_image_values(width.values, 4,
			CSS_BORDER_IMAGE_WIDTH_LENGTH, ex_size);

	return set_border_image_width(style, type, &width);
}

css_error compute_absolute_border_image_outset(css_computed_style *style,
		const css_hint_length *ex_size)
{
	css_computed_border_image_outset_data outset;
	uint8_t type = get_border_image_outset(style, &outset);

	if (type != CSS_BORDER_IMAGE_OUTSET_SET) {
		return CSS_OK;
	}

	compute_absolute_border_image_values(outset.values, 4,
			CSS_BORDER_IMAGE_OUTSET_LENGTH, ex_size);

	return set_border_image_outset(style, type, &outset);
}

/**
 * Compute the absolute value of length
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \param get        Function to read length
 * \param set        Function to write length
 * \return CSS_OK on success
 */
css_error compute_absolute_length(css_computed_style *style,
		const css_hint_length *ex_size,
		uint8_t (*get)(const css_computed_style *style,
				css_fixed *len, css_unit *unit),
		css_error (*set)(css_computed_style *style, uint8_t type,
				css_fixed len, css_unit unit))
{
	css_fixed length;
	css_unit unit;
	uint8_t type;

	type = get(style, &length, &unit);

	if (type == CSS_WIDTH_SET && unit == CSS_UNIT_EX) {
		length = FMUL(length, ex_size->value);
		unit = ex_size->unit;

		return set(style, type, length, unit);
	}

	return CSS_OK;
}


/**
 * Compute the absolute value of length pair
 *
 * \param style      Style to process
 * \param ex_size    Ex size, in ems
 * \param get        Function to read length
 * \param set        Function to write length
 * \return CSS_OK on success
 */
css_error compute_absolute_length_pair(css_computed_style *style,
		const css_hint_length *ex_size,
		uint8_t (*get)(const css_computed_style *style,
				css_fixed *len1, css_unit *unit1,
				css_fixed *len2, css_unit *unit2),
		css_error (*set)(css_computed_style *style, uint8_t type,
				css_fixed len1, css_unit unit1,
				css_fixed len2, css_unit unit2))
{
	css_fixed length1, length2;
	css_unit unit1, unit2;
	uint8_t type;

	type = get(style, &length1, &unit1, &length2, &unit2);

	if (type != CSS_BACKGROUND_POSITION_SET) {
		return CSS_OK;
	}

	if (unit1 == CSS_UNIT_EX) {
		length1 = FMUL(length1, ex_size->value);
		unit1 = ex_size->unit;
	}

	if (unit2 == CSS_UNIT_EX) {
		length2 = FMUL(length2, ex_size->value);
		unit2 = ex_size->unit;
	}

	return set(style, type, length1, unit1, length2, unit2);
}

uint8_t css_computed_grid_column_start(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_grid_column_start(style, length, unit);
}

uint8_t css_computed_grid_column_end(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_grid_column_end(style, length, unit);
}


uint8_t css_computed_grid_row_start(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_grid_row_start(style, length, unit);
}

uint8_t css_computed_grid_row_end(const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_grid_row_end(style, length, unit);
}

uint8_t css_computed_grid_template_columns(
		const css_computed_style *style,
        int32_t* n_values,
		css_fixed** values, css_unit** units)
{
    return get_grid_template_columns(style, n_values, values, units);
}

uint8_t css_computed_grid_template_rows(
		const css_computed_style *style,
        int32_t* n_values,
		css_fixed** values, css_unit** units)
{
    return get_grid_template_rows(style, n_values, values, units);
}

uint8_t css_computed_grid_template_areas(
		const css_computed_style *style,
		lwc_string ***rows)
{
	return get_grid_template_areas(style, rows);
}

uint8_t css_computed_grid_auto_flow(
		const css_computed_style *style)
{
	return get_grid_auto_flow(style);
}

uint8_t css_computed_grid_auto_rows(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_grid_auto_rows(style, length, unit);
}

uint8_t css_computed_grid_auto_columns(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	return get_grid_auto_columns(style, length, unit);
}

uint8_t css_computed_grid_area(
		const css_computed_style *style,
		lwc_string **name)
{
	return get_grid_area(style, name);
}

uint8_t css_computed_border_top_left_radius(const css_computed_style *style,
        css_fixed *x, css_unit *xu, css_fixed *y, css_unit *yu)
{
    return get_border_top_left_radius(style, x, xu, y, yu);
}

uint8_t css_computed_border_top_right_radius(const css_computed_style *style,
        css_fixed *x, css_unit *xu, css_fixed *y, css_unit *yu)
{
    return get_border_top_right_radius(style, x, xu, y, yu);
}

uint8_t css_computed_border_bottom_left_radius(const css_computed_style *style,
        css_fixed *x, css_unit *xu, css_fixed *y, css_unit *yu)
{
    return get_border_bottom_left_radius(style, x, xu, y, yu);
}

uint8_t css_computed_border_bottom_right_radius(const css_computed_style *style,
        css_fixed *x, css_unit *xu, css_fixed *y, css_unit *yu)
{
    return get_border_bottom_right_radius(style, x, xu, y, yu);
}

uint8_t css_computed_text_align_last(const css_computed_style *style)
{
    return get_text_align_last(style);
}

uint8_t css_computed_text_justify(const css_computed_style *style,
        css_fixed *length, css_unit *unit)
{
    (void)length;
    (void)unit;
    return get_text_justify(style);
}

const css_computed_text_shadow_list *css_computed_text_shadows(
        const css_computed_style *style)
{
    return style ? style->text_shadows : NULL;
}

uint8_t css_computed_box_shadow(
        const css_computed_style *style,
        css_fixed* box_shadow_offset_x, css_unit* box_shadow_offset_x_unit,
        css_fixed* box_shadow_offset_y, css_unit* box_shadow_offset_y_unit,
        css_fixed* box_shadow_blur, css_unit* box_shadow_blur_unit,
        css_fixed* box_shadow_spread, css_unit* box_shadow_spread_unit,
        css_color* box_shadow_color)
{
    return get_box_shadow(style,
            box_shadow_offset_x, box_shadow_offset_x_unit,
            box_shadow_offset_y, box_shadow_offset_y_unit,
            box_shadow_blur, box_shadow_blur_unit,
            box_shadow_spread, box_shadow_spread_unit,
            box_shadow_color);
}

uint32_t css_computed_box_shadow_count(const css_computed_style *style)
{
    uint8_t type = get_box_shadow(style, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

    if (type == CSS_BOX_SHADOW_NONE || type == CSS_BOX_SHADOW_INHERIT) {
        return 0;
    }

    return get_box_shadow_count(style);
}

uint8_t css_computed_box_shadow_layer(
        const css_computed_style *style,
        uint32_t index,
        css_fixed* box_shadow_offset_x, css_unit* box_shadow_offset_x_unit,
        css_fixed* box_shadow_offset_y, css_unit* box_shadow_offset_y_unit,
        css_fixed* box_shadow_blur, css_unit* box_shadow_blur_unit,
        css_fixed* box_shadow_spread, css_unit* box_shadow_spread_unit,
        css_color* box_shadow_color)
{
    uint8_t base_type = get_box_shadow(style, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    if (base_type == CSS_BOX_SHADOW_NONE || base_type == CSS_BOX_SHADOW_INHERIT) {
        return base_type;
    }

    uint32_t count = get_box_shadow_count(style);
    const css_computed_box_shadow_item *items = get_box_shadow_items(style);
    if (items == NULL || index >= count) {
        return CSS_BOX_SHADOW_NONE;
    }

    const css_computed_box_shadow_item *it = &items[index];
    if (box_shadow_offset_x) *box_shadow_offset_x = it->offset_x;
    if (box_shadow_offset_x_unit) *box_shadow_offset_x_unit = it->offset_x_unit;
    if (box_shadow_offset_y) *box_shadow_offset_y = it->offset_y;
    if (box_shadow_offset_y_unit) *box_shadow_offset_y_unit = it->offset_y_unit;
    if (box_shadow_blur) *box_shadow_blur = it->blur;
    if (box_shadow_blur_unit) *box_shadow_blur_unit = it->blur_unit;
    if (box_shadow_spread) *box_shadow_spread = it->spread;
    if (box_shadow_spread_unit) *box_shadow_spread_unit = it->spread_unit;
    if (box_shadow_color) *box_shadow_color = it->color;

    return it->type;
}

bool css_computed_box_shadow_layer_is_inset(
        const css_computed_style *style,
        uint32_t index)
{
    uint8_t base_type = get_box_shadow(style,
            NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    if (base_type == CSS_BOX_SHADOW_NONE || base_type == CSS_BOX_SHADOW_INHERIT) {
        return false;
    }

    uint32_t count = get_box_shadow_count(style);
    const css_computed_box_shadow_item *items = get_box_shadow_items(style);
    if (items == NULL || index >= count) {
        return false;
    }

    return (items[index].type & CSS_BOX_SHADOW_INSET) != 0;
}

css_error css_computed_custom_property(
        const css_computed_style *style,
        const char *var_name,
        const char **out_value)
{
    if (style == NULL || var_name == NULL || out_value == NULL) {
        return CSS_BADPARM;
    }

    *out_value = NULL;

    if (style->custom_properties == NULL || style->custom_property_count == 0) {
        return CSS_OK;
    }

    for (uint32_t i = 0; i < style->custom_property_count; i++) {
        const css_computed_custom_property_item *it = &style->custom_properties[i];
        if (it->name == NULL || it->value == NULL) {
            continue;
        }

        const char *name = lwc_string_data(it->name);
        if (name != NULL && strcmp(name, var_name) == 0) {
            *out_value = lwc_string_data(it->value);
            break;
        }
    }

    return CSS_OK;
}

uint32_t css_computed_custom_property_count(
        const css_computed_style *style)
{
    if (style == NULL) {
        return 0;
    }
    return style->custom_property_count;
}

css_error css_computed_custom_property_by_index(
        const css_computed_style *style,
        uint32_t index,
        const char **out_name,
        const char **out_value)
{
    if (style == NULL || out_name == NULL || out_value == NULL) {
        return CSS_BADPARM;
    }

    *out_name = NULL;
    *out_value = NULL;

    if (style->custom_properties == NULL ||
            index >= style->custom_property_count) {
        return CSS_BADPARM;
    }

    const css_computed_custom_property_item *it =
            &style->custom_properties[index];

    if (it->name != NULL) {
        *out_name = lwc_string_data(it->name);
    }
    if (it->value != NULL) {
        *out_value = lwc_string_data(it->value);
    }

    return CSS_OK;
}

uint8_t css_computed_word_break(const css_computed_style *style)
{
    return get_word_break(style);
}

uint8_t css_computed_line_break(
        const css_computed_style *style)
{
    return get_line_break(style);
}

uint8_t css_computed_word_wrap(const css_computed_style *style)
{
    return get_word_wrap(style);
}

uint8_t css_computed_baseline_shift(const css_computed_style *style)
{
    return get_baseline_shift(style);
}

uint8_t css_computed_clip_path(const css_computed_style *style,
        lwc_string **string)
{
    return get_clip_path(style, string);
}

uint8_t css_computed_clip_rule(const css_computed_style *style)
{
    return get_clip_rule(style);
}

uint8_t css_computed_comp_op(const css_computed_style *style)
{
    return get_comp_op(style);
}

uint8_t css_computed_enable_background(const css_computed_style *style)
{
    return get_enable_background(style);
}

uint8_t css_computed_fill(const css_computed_style *style,
        lwc_string **string, css_color* color)
{
    return get_fill(style, string, color);
}

uint8_t css_computed_fill_opacity(const css_computed_style *style,
        css_fixed *length)
{
    return get_fill_opacity(style, length);
}

uint8_t css_computed_fill_rule(const css_computed_style *style)
{
    return get_fill_rule(style);
}

const css_computed_filter_list *css_computed_filters(
        const css_computed_style *style)
{
    if (style == NULL || style->filter_properties == NULL)
        return NULL;
    return style->filter_properties;
}

uint8_t css_computed_filter_type(const css_computed_style *style)
{
    if (style == NULL)
        return CSS_FILTER_INHERIT;
    return get_filter(style, NULL);
}

uint8_t css_computed_flood_color(const css_computed_style *style,
        css_color *color)
{
    return get_flood_color(style, color);
}

uint8_t css_computed_flood_opacity(const css_computed_style *style,
        css_fixed *length)
{
    return get_flood_opacity(style, length);
}

uint8_t css_computed_font_stretch(const css_computed_style *style)
{
    return get_font_stretch(style);
}

uint8_t css_computed_marker_start(const css_computed_style *style,
        lwc_string **string)
{
    return get_marker_start(style, string);
}

uint8_t css_computed_marker_mid(const css_computed_style *style,
        lwc_string **string)
{
    return get_marker_mid(style, string);
}

uint8_t css_computed_marker_end(const css_computed_style *style,
        lwc_string **string)
{
    return get_marker_end(style, string);
}

uint8_t css_computed_mask(const css_computed_style *style,
        lwc_string **string)
{
    return get_mask(style, string);
}

uint8_t css_computed_shape_rendering(const css_computed_style *style)
{
    return get_shape_rendering(style);
}

uint8_t css_computed_stop_color(const css_computed_style *style,
        css_color *color)
{
    return get_stop_color(style, color);
}

uint8_t css_computed_stop_opacity(const css_computed_style *style,
        css_fixed *length)
{
    return get_stop_opacity(style, length);
}

uint8_t css_computed_stroke(
        const css_computed_style *style,
        lwc_string **string, css_color* color)
{
    return get_stroke(style, string, color);
}

uint8_t css_computed_stroke_width(const css_computed_style *style,
        css_fixed *length, css_unit *unit)
{
    return get_stroke_width(style, length, unit);
}

uint8_t css_computed_stroke_opacity(const css_computed_style *style,
        css_fixed *length)
{
    return get_stroke_opacity(style, length);
}

uint8_t css_computed_stroke_dasharray(
		const css_computed_style *style,
        int32_t* n_values,
		css_fixed** values, css_unit** units)
{
    return get_stroke_dasharray(style, n_values, values, units);
}

uint8_t css_computed_stroke_dashoffset(const css_computed_style *style,
        css_fixed *length, css_unit *unit)
{
    return get_stroke_dashoffset(style, length, unit);
}

uint8_t css_computed_stroke_linecap(const css_computed_style *style)
{
    return get_stroke_linecap(style);
}

uint8_t css_computed_stroke_linejoin(const css_computed_style *style)
{
    return get_stroke_linejoin(style);
}

uint8_t css_computed_stroke_miterlimit(const css_computed_style *style,
        css_fixed *length)
{
    return get_stroke_miterlimit(style, length);
}

uint8_t css_computed_text_anchor(const css_computed_style *style)
{
    return get_text_anchor(style);
}

uint8_t css_computed_text_rendering(const css_computed_style *style)
{
    return get_text_rendering(style);
}

uint8_t css_computed_transform(const css_computed_style *style,
        const css_transform_function **items, uint32_t *count)
{
    return get_transform(style, items, count);
}

uint8_t css_computed_transform_origin(const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit)
{
    return get_transform_origin(style, x, x_unit, y, y_unit);
}


uint8_t css_computed_appearance(const css_computed_style *style)
{
    return get_appearance(style);
}

bool css_computed_style_is_equal(struct css_computed_style *a,
        struct css_computed_style *b)
{
    return css__arena_style_is_equal(a, b);
}

uint8_t css_computed_foil_color_info(
        const css_computed_style *style, css_color *color)
{
    return get__foil_color_info(style, color);
}

uint8_t css_computed_foil_color_warning(
        const css_computed_style *style, css_color *color)
{
    return get__foil_color_warning(style, color);
}

uint8_t css_computed_foil_color_danger(
        const css_computed_style *style, css_color *color)
{
    return get__foil_color_danger(style, color);
}

uint8_t css_computed_foil_color_success(
        const css_computed_style *style, css_color *color)
{
    return get__foil_color_success(style, color);
}

uint8_t css_computed_foil_color_primary(
        const css_computed_style *style, css_color *color)
{
    return get__foil_color_primary(style, color);
}

uint8_t css_computed_foil_color_secondary(
        const css_computed_style *style, css_color *color)
{
    return get__foil_color_secondary(style, color);
}

uint8_t css_computed_foil_candidate_marks(
        const css_computed_style *style, lwc_string **marks)
{
    return get__foil_candidate_marks(style, marks);
}

uint8_t css_computed_background_size(const css_computed_style *style,
        css_fixed *hlength, css_unit *hunit,
        css_fixed *vlength, css_unit *vunit)
{
    return get_background_size(style, hlength, hunit, vlength, vunit);
}

/**
 * Parse a var() expression and resolve it against the computed style.
 *
 * Expected formats:
 *   var(--name)
 *   var(--name, fallback)
 *
 * \param style     The computed style containing custom properties
 * \param expr      The var() expression string
 * \param out_value On success, set to a newly allocated NUL-terminated string
 *                  containing the resolved value (caller must free()), or set
 *                  to NULL if the variable is not found and no fallback is
 *                  provided.
 * \return CSS_OK on success, CSS_BADPARM on bad parameters.
 */
css_error css_computed_custom_property_resolve(
        const css_computed_style *style,
        const char *expr,
        char **out_value)
{
    if (style == NULL || expr == NULL || out_value == NULL) {
        return CSS_BADPARM;
    }

    *out_value = NULL;

    /* Skip leading whitespace */
    const char *p = expr;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f') {
        p++;
    }

    /* Check for var( prefix (case-insensitive) */
    if (strncasecmp(p, "var(", 4) != 0) {
        /* Not a var() expression — return the expression itself as-is */
        *out_value = strdup(expr);
        if (*out_value == NULL) {
            return CSS_NOMEM;
        }
        return CSS_OK;
    }

    p += 4;

    /* Skip whitespace after '(' */
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f') {
        p++;
    }

    /* Extract variable name (starts with --) */
    const char *name_start = p;
    if (p[0] != '-' || p[1] != '-') {
        return CSS_OK; /* Invalid var() syntax */
    }
    p += 2;
    while (*p && *p != ',' && *p != ')' && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != '\f') {
        p++;
    }
    size_t name_len = p - name_start;

    /* Skip whitespace before ',' or ')' */
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f') {
        p++;
    }

    const char *fallback_start = NULL;
    size_t fallback_len = 0;

    if (*p == ',') {
        p++;
        /* Skip whitespace after ',' */
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f') {
            p++;
        }
        fallback_start = p;
        /* Find the matching ')' */
        int depth = 1;
        const char *end = p;
        while (*end && depth > 0) {
            if (*end == '(') {
                depth++;
            } else if (*end == ')') {
                depth--;
            }
            if (depth > 0) {
                end++;
            }
        }
        /* Trim trailing whitespace from fallback */
        fallback_len = end - fallback_start;
        while (fallback_len > 0) {
            char ch = fallback_start[fallback_len - 1];
            if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f') {
                fallback_len--;
            } else {
                break;
            }
        }
    }

    /* Look up the custom property */
    if (style->custom_properties != NULL && style->custom_property_count > 0) {
        for (uint32_t i = 0; i < style->custom_property_count; i++) {
            const css_computed_custom_property_item *it =
                    &style->custom_properties[i];
            if (it->name == NULL || it->value == NULL) {
                continue;
            }
            const char *name = lwc_string_data(it->name);
            if (name != NULL && strncmp(name, name_start, name_len) == 0
                    && strlen(name) == name_len) {
                const char *v = lwc_string_data(it->value);
                if (v == NULL) {
                    return CSS_OK;
                }
                *out_value = strdup(v);
                if (*out_value == NULL) {
                    return CSS_NOMEM;
                }
                return CSS_OK;
            }
        }
    }

    if (fallback_start != NULL && fallback_len > 0) {
        char *dup = malloc(fallback_len + 1);
        if (dup == NULL) {
            return CSS_NOMEM;
        }
        memcpy(dup, fallback_start, fallback_len);
        dup[fallback_len] = '\0';
        *out_value = dup;
    }

    return CSS_OK;
}

uint32_t css_computed_var_ref_count(
        const css_computed_style *style)
{
    if (style == NULL) {
        return 0;
    }
    return style->var_ref_count;
}

css_error css_computed_var_ref_by_index(
        const css_computed_style *style,
        uint32_t index,
        const char **out_property_name,
        const char **out_value)
{
    if (style == NULL || out_property_name == NULL || out_value == NULL) {
        return CSS_BADPARM;
    }

    *out_property_name = NULL;
    *out_value = NULL;

    if (style->var_refs == NULL || index >= style->var_ref_count) {
        return CSS_BADPARM;
    }

    const css_computed_var_ref_item *it = &style->var_refs[index];
    if (it->property_name != NULL) {
        *out_property_name = lwc_string_data(it->property_name);
    }
    if (it->value != NULL) {
        *out_value = lwc_string_data(it->value);
    }

    return CSS_OK;
}

css_error css_computed_var_ref_by_property(
        const css_computed_style *style,
        const char *property_name,
        const char **out_value)
{
    if (style == NULL || property_name == NULL || out_value == NULL) {
        return CSS_BADPARM;
    }

    *out_value = NULL;

    if (style->var_refs == NULL || style->var_ref_count == 0) {
        return CSS_OK;
    }

    for (uint32_t i = 0; i < style->var_ref_count; i++) {
        if (style->var_refs[i].property_name != NULL) {
            const char *pn = lwc_string_data(style->var_refs[i].property_name);
            if (strcmp(pn, property_name) == 0) {
                if (style->var_refs[i].value != NULL) {
                    *out_value = lwc_string_data(style->var_refs[i].value);
                }
                return CSS_OK;
            }
        }
    }

    return CSS_OK;
}

css_calc_node *css_computed_style_get_calc(
        const css_computed_style *style, uint32_t calc_index)
{
    if (style == NULL || style->calc_expressions == NULL)
        return NULL;
    if (calc_index >= style->calc_expression_count)
        return NULL;
    return style->calc_expressions[calc_index];
}

uint32_t css_computed_background_gradient_count(
        const css_computed_style *style)
{
    if (style == NULL)
        return 0;
    return style->background_gradients != NULL
        ? style->background_gradients->count : 0;
}

const css_gradient *css_computed_background_gradient(
        const css_computed_style *style,
        uint32_t index)
{
    if (style == NULL || style->background_gradients == NULL)
        return NULL;
    if (index >= style->background_gradients->count)
        return NULL;
    return &style->background_gradients->gradients[index];
}

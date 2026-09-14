#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"
#include "utils/utils.h"

#include <string.h>

typedef struct border_image_quad_value {
	uint8_t types[4];
	css_fixed values[4];
	uint32_t units[4];
	bool fill;
} border_image_quad_value;

static bool border_image_match_ident(css_language *c, const css_token *token,
		uint32_t idx)
{
	bool match = false;

	if (token == NULL || token->type != CSS_TOKEN_IDENT) {
		return false;
	}

	return (lwc_string_caseless_isequal(token->idata, c->strings[idx],
			&match) == lwc_error_ok && match);
}

static css_error border_image_parse_number_token(const css_token *token,
		css_fixed *value)
{
	size_t consumed = 0;

	if (token == NULL || token->type != CSS_TOKEN_NUMBER) {
		return CSS_INVALID;
	}

	*value = css__number_from_lwc_string(token->idata, false, &consumed);
	if (consumed != lwc_string_length(token->idata)) {
		return CSS_INVALID;
	}

	return CSS_OK;
}

static void border_image_expand_quad(uint32_t count, uint8_t *types,
		css_fixed *values, uint32_t *units)
{
	uint8_t t[4];
	css_fixed v[4];
	uint32_t u[4];

	t[0] = types[0];
	v[0] = values[0];
	u[0] = units[0];

	switch (count) {
	case 1:
		t[1] = t[2] = t[3] = t[0];
		v[1] = v[2] = v[3] = v[0];
		u[1] = u[2] = u[3] = u[0];
		break;
	case 2:
		t[1] = types[1];
		t[2] = t[0];
		t[3] = t[1];
		v[1] = values[1];
		v[2] = v[0];
		v[3] = v[1];
		u[1] = units[1];
		u[2] = u[0];
		u[3] = u[1];
		break;
	case 3:
		t[1] = types[1];
		t[2] = types[2];
		t[3] = t[1];
		v[1] = values[1];
		v[2] = values[2];
		v[3] = v[1];
		u[1] = units[1];
		u[2] = units[2];
		u[3] = u[1];
		break;
	default:
		t[1] = types[1];
		t[2] = types[2];
		t[3] = types[3];
		v[1] = values[1];
		v[2] = values[2];
		v[3] = values[3];
		u[1] = units[1];
		u[2] = units[2];
		u[3] = units[3];
		break;
	}

	for (uint32_t i = 0; i < 4; i++) {
		types[i] = t[i];
		values[i] = v[i];
		units[i] = u[i];
	}
}

static uint32_t border_image_pack_descriptor(const border_image_quad_value *quad)
{
	uint32_t descriptor = quad->fill ? (1u << 16) : 0;

	for (uint32_t i = 0; i < 4; i++) {
		descriptor |= ((uint32_t) quad->types[i] & 0xf) << (i * 4);
	}

	return descriptor;
}

static css_error border_image_append_quad(css_style *result,
		enum css_properties_e property, uint16_t op,
		const border_image_quad_value *quad)
{
	css_error error;
	uint32_t descriptor = border_image_pack_descriptor(quad);

	error = css__stylesheet_style_appendOPV(result, property, 0, op);
	if (error != CSS_OK) {
		return error;
	}

	error = css__stylesheet_style_append(result, descriptor);
	if (error != CSS_OK) {
		return error;
	}

	for (uint32_t i = 0; i < 4; i++) {
		error = css__stylesheet_style_append(result, quad->values[i]);
		if (error != CSS_OK) {
			return error;
		}
	}

	for (uint32_t i = 0; i < 4; i++) {
		error = css__stylesheet_style_append(result, quad->units[i]);
		if (error != CSS_OK) {
			return error;
		}
	}

	return CSS_OK;
}

static css_error border_image_parse_source_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		uint16_t *value, uint32_t *uri_snumber)
{
	int orig_ctx = *ctx;
	const css_token *token;
	css_error error;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}

	if (border_image_match_ident(c, token, NONE)) {
		parserutils_vector_iterate(vector, ctx);
		*value = BORDER_IMAGE_SOURCE_NONE;
		*uri_snumber = 0;
		return CSS_OK;
	}

	if (token->type != CSS_TOKEN_URI) {
		return CSS_INVALID;
	}

	lwc_string *uri = NULL;
	error = c->sheet->resolve(c->sheet->resolve_pw, c->sheet->url,
			token->idata, &uri);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = css__stylesheet_string_add(c->sheet, uri, uri_snumber);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	parserutils_vector_iterate(vector, ctx);
	*value = BORDER_IMAGE_SOURCE_URI;
	return CSS_OK;
}

static css_error border_image_parse_slice_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		border_image_quad_value *quad, bool allow_fill,
		css_style *result)
{
	int orig_ctx = *ctx;
	uint32_t count = 0;
	bool fill = false;

	memset(quad, 0, sizeof(*quad));

	while (count < 4) {
		const css_token *token = parserutils_vector_peek(vector, *ctx);
		css_fixed value;
		uint32_t unit;
		css_error error;

		if (token == NULL) {
			break;
		}

		if (allow_fill && fill == false && border_image_match_ident(c, token, FILL)) {
			parserutils_vector_iterate(vector, ctx);
			fill = true;
			consumeWhitespace(vector, ctx);
			continue;
		}

		if (token->type == CSS_TOKEN_NUMBER) {
			error = border_image_parse_number_token(token, &value);
			if (error != CSS_OK || value < 0) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			parserutils_vector_iterate(vector, ctx);
			quad->types[count] = CSS_BORDER_IMAGE_SLICE_NUMBER;
			quad->units[count] = UNIT_PX;
		} else {
			error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, &value, &unit, result);
			if (error != CSS_OK) {
				break;
			}

			if (value < 0 || unit != UNIT_PCT) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}

			quad->types[count] = CSS_BORDER_IMAGE_SLICE_PERCENT;
			quad->units[count] = UNIT_PCT;
		}

		quad->values[count] = value;
		count++;
		consumeWhitespace(vector, ctx);
	}

	if (allow_fill && fill == false) {
		const css_token *token = parserutils_vector_peek(vector, *ctx);
		if (token != NULL && border_image_match_ident(c, token, FILL)) {
			parserutils_vector_iterate(vector, ctx);
			fill = true;
			consumeWhitespace(vector, ctx);
		}
	}

	if (count == 0) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	border_image_expand_quad(count, quad->types, quad->values, quad->units);
	quad->fill = fill;
	return CSS_OK;
}

static css_error border_image_parse_width_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		border_image_quad_value *quad, css_style *result)
{
	int orig_ctx = *ctx;
	uint32_t count = 0;

	memset(quad, 0, sizeof(*quad));

	while (count < 4) {
		const css_token *token = parserutils_vector_peek(vector, *ctx);
		css_fixed value;
		uint32_t unit;
		css_error error;

		if (token == NULL) {
			break;
		}

		if (border_image_match_ident(c, token, AUTO)) {
			parserutils_vector_iterate(vector, ctx);
			quad->types[count] = CSS_BORDER_IMAGE_WIDTH_AUTO;
			quad->values[count] = 0;
			quad->units[count] = UNIT_PX;
			count++;
			consumeWhitespace(vector, ctx);
			continue;
		}

		if (token->type == CSS_TOKEN_NUMBER) {
			error = border_image_parse_number_token(token, &value);
			if (error != CSS_OK || value < 0) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			parserutils_vector_iterate(vector, ctx);
			quad->types[count] = CSS_BORDER_IMAGE_WIDTH_NUMBER;
			quad->units[count] = UNIT_PX;
		} else {
			error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, &value, &unit, result);
			if (error != CSS_OK) {
				break;
			}

			if (value < 0 || unit & UNIT_ANGLE || unit & UNIT_TIME ||
					unit & UNIT_FREQ) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}

			if (unit == UNIT_PCT) {
				quad->types[count] = CSS_BORDER_IMAGE_WIDTH_PERCENT;
				quad->units[count] = UNIT_PCT;
			} else {
			quad->types[count] = CSS_BORDER_IMAGE_WIDTH_LENGTH;
			quad->units[count] = unit;
			}
		}

		quad->values[count] = value;
		count++;
		consumeWhitespace(vector, ctx);
	}

	if (count == 0) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	border_image_expand_quad(count, quad->types, quad->values, quad->units);
	return CSS_OK;
}

static css_error border_image_parse_outset_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		border_image_quad_value *quad, css_style *result)
{
	int orig_ctx = *ctx;
	uint32_t count = 0;

	memset(quad, 0, sizeof(*quad));

	while (count < 4) {
		const css_token *token = parserutils_vector_peek(vector, *ctx);
		css_fixed value;
		uint32_t unit;
		css_error error;

		if (token == NULL) {
			break;
		}

		if (token->type == CSS_TOKEN_NUMBER) {
			error = border_image_parse_number_token(token, &value);
			if (error != CSS_OK || value < 0) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			parserutils_vector_iterate(vector, ctx);
			quad->types[count] = CSS_BORDER_IMAGE_OUTSET_NUMBER;
			quad->units[count] = UNIT_PX;
		} else {
			error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX, &value, &unit, result);
			if (error != CSS_OK) {
				break;
			}

			if (value < 0 || unit == UNIT_PCT || unit & UNIT_ANGLE ||
					unit & UNIT_TIME || unit & UNIT_FREQ) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}

			quad->types[count] = CSS_BORDER_IMAGE_OUTSET_LENGTH;
			quad->units[count] = unit;
		}

		quad->values[count] = value;
		count++;
		consumeWhitespace(vector, ctx);
	}

	if (count == 0) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	border_image_expand_quad(count, quad->types, quad->values, quad->units);
	return CSS_OK;
}

static bool border_image_repeat_keyword(css_language *c, const css_token *token,
		uint16_t *value)
{
	if (border_image_match_ident(c, token, REPEAT)) {
		*value = CSS_BORDER_IMAGE_REPEAT_REPEAT;
		return true;
	}
	if (border_image_match_ident(c, token, ROUND)) {
		*value = CSS_BORDER_IMAGE_REPEAT_ROUND;
		return true;
	}
	if (border_image_match_ident(c, token, SPACE)) {
		*value = CSS_BORDER_IMAGE_REPEAT_SPACE;
		return true;
	}
	if (border_image_match_ident(c, token, STRETCH)) {
		*value = CSS_BORDER_IMAGE_REPEAT_STRETCH;
		return true;
	}

	return false;
}

static uint16_t border_image_repeat_pack(uint16_t horizontal, uint16_t vertical)
{
	static const uint16_t hmap[] = {
		BORDER_IMAGE_REPEAT_H_STRETCH,
		BORDER_IMAGE_REPEAT_H_REPEAT,
		BORDER_IMAGE_REPEAT_H_ROUND,
		BORDER_IMAGE_REPEAT_H_SPACE
	};
	static const uint16_t vmap[] = {
		BORDER_IMAGE_REPEAT_V_STRETCH,
		BORDER_IMAGE_REPEAT_V_REPEAT,
		BORDER_IMAGE_REPEAT_V_ROUND,
		BORDER_IMAGE_REPEAT_V_SPACE
	};

	return hmap[horizontal] | vmap[vertical];
}

static css_error border_image_parse_repeat_value(css_language *c,
		const parserutils_vector *vector, int *ctx, uint16_t *value)
{
	int orig_ctx = *ctx;
	const css_token *token;
	uint16_t horizontal;
	uint16_t vertical;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL || border_image_repeat_keyword(c, token, &horizontal) == false) {
		return CSS_INVALID;
	}

	parserutils_vector_iterate(vector, ctx);
	consumeWhitespace(vector, ctx);

	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && border_image_repeat_keyword(c, token, &vertical)) {
		parserutils_vector_iterate(vector, ctx);
	} else {
		vertical = horizontal;
	}

	if (horizontal > CSS_BORDER_IMAGE_REPEAT_SPACE ||
			vertical > CSS_BORDER_IMAGE_REPEAT_SPACE) {
		*ctx = orig_ctx;
		return CSS_INVALID;
	}

	*value = border_image_repeat_pack(horizontal, vertical);
	return CSS_OK;
}

static css_error border_image_append_source(css_style *result,
		uint16_t value, uint32_t uri_snumber)
{
	css_error error = css__stylesheet_style_appendOPV(result,
			CSS_PROP_BORDER_IMAGE_SOURCE, 0, value);
	if (error != CSS_OK) {
		return error;
	}

	if (value == BORDER_IMAGE_SOURCE_URI) {
		error = css__stylesheet_style_append(result, uri_snumber);
	}

	return error;
}

static css_error border_image_append_repeat(css_style *result, uint16_t value)
{
	return css__stylesheet_style_appendOPV(result,
			CSS_PROP_BORDER_IMAGE_REPEAT, 0, value);
}

static void border_image_default_width(border_image_quad_value *quad)
{
	memset(quad, 0, sizeof(*quad));
	for (uint32_t i = 0; i < 4; i++) {
		quad->types[i] = CSS_BORDER_IMAGE_WIDTH_NUMBER;
		quad->values[i] = INTTOFIX(1);
		quad->units[i] = UNIT_PX;
	}
}

static void border_image_default_outset(border_image_quad_value *quad)
{
	memset(quad, 0, sizeof(*quad));
	for (uint32_t i = 0; i < 4; i++) {
		quad->types[i] = CSS_BORDER_IMAGE_OUTSET_NUMBER;
		quad->values[i] = 0;
		quad->units[i] = UNIT_PX;
	}
}

css_error css__parse_border_image_slice(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	border_image_quad_value quad;
	css_error error;

	if (token == NULL) {
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		error = css_stylesheet_style_inherit(result,
				CSS_PROP_BORDER_IMAGE_SLICE);
		if (error == CSS_OK) {
			parserutils_vector_iterate(vector, ctx);
		}
		return error;
	}

	error = border_image_parse_slice_value(c, vector, ctx, &quad, true, result);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_quad(result, CSS_PROP_BORDER_IMAGE_SLICE,
			BORDER_IMAGE_SLICE_SET, &quad);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}

	return error;
}

css_error css__parse_border_image_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	border_image_quad_value quad;
	css_error error;

	if (token == NULL) {
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		error = css_stylesheet_style_inherit(result,
				CSS_PROP_BORDER_IMAGE_WIDTH);
		if (error == CSS_OK) {
			parserutils_vector_iterate(vector, ctx);
		}
		return error;
	}

	error = border_image_parse_width_value(c, vector, ctx, &quad, result);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_quad(result, CSS_PROP_BORDER_IMAGE_WIDTH,
			BORDER_IMAGE_WIDTH_SET, &quad);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}

	return error;
}

css_error css__parse_border_image_outset(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	border_image_quad_value quad;
	css_error error;

	if (token == NULL) {
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		error = css_stylesheet_style_inherit(result,
				CSS_PROP_BORDER_IMAGE_OUTSET);
		if (error == CSS_OK) {
			parserutils_vector_iterate(vector, ctx);
		}
		return error;
	}

	error = border_image_parse_outset_value(c, vector, ctx, &quad, result);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_quad(result, CSS_PROP_BORDER_IMAGE_OUTSET,
			BORDER_IMAGE_OUTSET_SET, &quad);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}

	return error;
}

css_error css__parse_border_image_repeat(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	uint16_t value;
	css_error error;

	if (token == NULL) {
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		error = css_stylesheet_style_inherit(result,
				CSS_PROP_BORDER_IMAGE_REPEAT);
		if (error == CSS_OK) {
			parserutils_vector_iterate(vector, ctx);
		}
		return error;
	}

	error = border_image_parse_repeat_value(c, vector, ctx, &value);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_repeat(result, value);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}

	return error;
}

css_error css__parse_border_image(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	css_error error;
	bool have_source = false;
	bool have_width = false;
	bool have_outset = false;
	bool have_repeat = false;
	uint16_t source_value = BORDER_IMAGE_SOURCE_NONE;
	uint32_t uri_snumber = 0;
	uint16_t repeat_value = border_image_repeat_pack(
			CSS_BORDER_IMAGE_REPEAT_STRETCH,
			CSS_BORDER_IMAGE_REPEAT_STRETCH);
	border_image_quad_value slice_quad;
	border_image_quad_value width_quad;
	border_image_quad_value outset_quad;

	if (token == NULL) {
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_IMAGE_SOURCE);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_IMAGE_SLICE);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_IMAGE_WIDTH);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_IMAGE_OUTSET);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_IMAGE_REPEAT);
		if (error == CSS_OK) {
			parserutils_vector_iterate(vector, ctx);
		}
		return error;
	}

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL &&
			border_image_parse_source_value(c, vector, ctx,
				&source_value, &uri_snumber) == CSS_OK) {
		have_source = true;
		consumeWhitespace(vector, ctx);
	}

	error = border_image_parse_slice_value(c, vector, ctx, &slice_quad, true, result);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && tokenIsChar(token, '/')) {
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);

		error = border_image_parse_width_value(c, vector, ctx, &width_quad, result);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return CSS_INVALID;
		}
		have_width = true;

		consumeWhitespace(vector, ctx);
		token = parserutils_vector_peek(vector, *ctx);
		if (token != NULL && tokenIsChar(token, '/')) {
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);

			error = border_image_parse_outset_value(c, vector, ctx, &outset_quad, result);
			if (error != CSS_OK) {
				*ctx = orig_ctx;
				return CSS_INVALID;
			}
			have_outset = true;
		}
	}

	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && !css__parse_is_important_boundary(token)) {
		error = border_image_parse_repeat_value(c, vector, ctx, &repeat_value);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return CSS_INVALID;
		}
		have_repeat = true;
		consumeWhitespace(vector, ctx);
	}

	if (have_width == false) {
		border_image_default_width(&width_quad);
	}
	if (have_outset == false) {
		border_image_default_outset(&outset_quad);
	}
	if (have_source == false) {
		source_value = BORDER_IMAGE_SOURCE_NONE;
		uri_snumber = 0;
	}
	if (have_repeat == false) {
		repeat_value = border_image_repeat_pack(
				CSS_BORDER_IMAGE_REPEAT_STRETCH,
				CSS_BORDER_IMAGE_REPEAT_STRETCH);
	}

	error = border_image_append_source(result, source_value, uri_snumber);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_quad(result, CSS_PROP_BORDER_IMAGE_SLICE,
			BORDER_IMAGE_SLICE_SET, &slice_quad);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_quad(result, CSS_PROP_BORDER_IMAGE_WIDTH,
			BORDER_IMAGE_WIDTH_SET, &width_quad);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_quad(result, CSS_PROP_BORDER_IMAGE_OUTSET,
			BORDER_IMAGE_OUTSET_SET, &outset_quad);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	error = border_image_append_repeat(result, repeat_value);
	if (error != CSS_OK) {
		*ctx = orig_ctx;
		return error;
	}

	return CSS_OK;
}

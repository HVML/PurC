#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

static css_error parse_radius_value(css_language *c,
		const parserutils_vector *vector, int *ctx, css_style *result,
		css_fixed *value, uint32_t *unit)
{
	css_error error = css__parse_unit_specifier(c, vector, ctx, UNIT_PX,
			value, unit, result);
	if (error != CSS_OK || (*unit & (UNIT_ANGLE | UNIT_TIME | UNIT_FREQ)) ||
			(*unit != UNIT_CALC && *value < 0)) {
		return CSS_INVALID;
	}
	return CSS_OK;
}

static void expand_four(uint32_t count, css_fixed *v, uint32_t *u)
{
	if (count == 1) { v[1]=v[2]=v[3]=v[0]; u[1]=u[2]=u[3]=u[0]; }
	else if (count == 2) { v[2]=v[0]; u[2]=u[0]; v[3]=v[1]; u[3]=u[1]; }
	else if (count == 3) { v[3]=v[1]; u[3]=u[1]; }
}

static css_error append_corner(css_style *result, enum css_properties_e prop,
		uint16_t setval, css_fixed x, uint32_t xu, css_fixed y, uint32_t yu)
{
	css_error error = css__stylesheet_style_appendOPV(result, prop, 0, setval);
	if (error == CSS_OK) error = css__stylesheet_style_vappend(result, 4,
			x, xu, y, yu);
	return error;
}

static css_error parse_corner(css_language *c, const parserutils_vector *vector,
		int *ctx, css_style *result, enum css_properties_e prop, uint16_t setval)
{
	int orig = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	css_fixed x, y;
	uint32_t xu, yu;
	css_error error;
	if (token != NULL && is_css_inherit(c, token)) {
		parserutils_vector_iterate(vector, ctx);
		return css_stylesheet_style_inherit(result, prop);
	}
	error = parse_radius_value(c, vector, ctx, result, &x, &xu);
	if (error != CSS_OK) { *ctx = orig; return error; }
	consumeWhitespace(vector, ctx);
	token = parserutils_vector_peek(vector, *ctx);
	if (token != NULL && !css__parse_is_important_boundary(token)) {
		error = parse_radius_value(c, vector, ctx, result, &y, &yu);
		if (error != CSS_OK) { *ctx = orig; return error; }
	} else { y=x; yu=xu; }
	error = append_corner(result, prop, setval, x, xu, y, yu);
	if (error != CSS_OK) *ctx = orig;
	return error;
}

#define CORNER_WRAPPER(NAME, PROP, SETVAL) \
css_error css__parse_##NAME##_impl(css_language *c, \
		const parserutils_vector *v, int *ctx, css_style *r, int np) \
{ (void)np; return parse_corner(c, v, ctx, r, PROP, SETVAL); }

CORNER_WRAPPER(border_top_left_radius, CSS_PROP_BORDER_TOP_LEFT_RADIUS, BORDER_TOP_LEFT_RADIUS_SET)
CORNER_WRAPPER(border_top_right_radius, CSS_PROP_BORDER_TOP_RIGHT_RADIUS, BORDER_TOP_RIGHT_RADIUS_SET)
CORNER_WRAPPER(border_bottom_right_radius, CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS, BORDER_BOTTOM_RIGHT_RADIUS_SET)
CORNER_WRAPPER(border_bottom_left_radius, CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS, BORDER_BOTTOM_LEFT_RADIUS_SET)

css_error css__parse_border_radius(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	int orig_ctx = *ctx;
	int prev_ctx;
	const css_token *token;
	css_fixed horizontal[4], vertical[4];
	uint32_t horizontal_unit[4], vertical_unit[4];
	uint32_t count = 0;
	css_error error;

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL) {
		return CSS_INVALID;
	}

	if (is_css_inherit(c, token)) {
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_TOP_LEFT_RADIUS);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_TOP_RIGHT_RADIUS);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS);
		if (error != CSS_OK) return error;
		error = css_stylesheet_style_inherit(result, CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS);
		if (error == CSS_OK) {
			parserutils_vector_iterate(vector, ctx);
		}
		return error;
	}

	do {
		prev_ctx = *ctx;

		if ((token != NULL) && is_css_inherit(c, token)) {
			*ctx = orig_ctx;
			return CSS_INVALID;
		}

		error = parse_radius_value(c, vector, ctx, result,
				&horizontal[count], &horizontal_unit[count]);
		if (error == CSS_OK) {
			count++;

			consumeWhitespace(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
		} else {
			token = NULL;
		}
	} while ((*ctx != prev_ctx) && (token != NULL) &&
			!css__parse_is_important_boundary(token) &&
			!(token->type == CSS_TOKEN_CHAR && tokenIsChar(token, '/')) && count < 4);

	if (count == 0) { *ctx = orig_ctx; return CSS_INVALID; }
	expand_four(count, horizontal, horizontal_unit);
	for (uint32_t i=0; i<4; i++) { vertical[i]=horizontal[i]; vertical_unit[i]=horizontal_unit[i]; }
	if (token != NULL && token->type == CSS_TOKEN_CHAR && tokenIsChar(token, '/')) {
		parserutils_vector_iterate(vector, ctx); consumeWhitespace(vector, ctx);
		uint32_t vc=0;
		while (vc < 4 && parse_radius_value(c, vector, ctx, result,
				&vertical[vc], &vertical_unit[vc]) == CSS_OK) {
			vc++; consumeWhitespace(vector, ctx);
		}
		if (vc == 0) { *ctx=orig_ctx; return CSS_INVALID; }
		expand_four(vc, vertical, vertical_unit);
	}

#define APPEND_RADIUS(OP, SETVAL, IDX) \
	error = append_corner(result, OP, SETVAL, horizontal[IDX], horizontal_unit[IDX], \
			vertical[IDX], vertical_unit[IDX]); if (error != CSS_OK) break;

	switch (count) {
	case 1:
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_LEFT_RADIUS, BORDER_TOP_LEFT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_RIGHT_RADIUS, BORDER_TOP_RIGHT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS, BORDER_BOTTOM_RIGHT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS, BORDER_BOTTOM_LEFT_RADIUS_SET, 0);
		break;
	case 2:
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_LEFT_RADIUS, BORDER_TOP_LEFT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_RIGHT_RADIUS, BORDER_TOP_RIGHT_RADIUS_SET, 1);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS, BORDER_BOTTOM_RIGHT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS, BORDER_BOTTOM_LEFT_RADIUS_SET, 1);
		break;
	case 3:
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_LEFT_RADIUS, BORDER_TOP_LEFT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_RIGHT_RADIUS, BORDER_TOP_RIGHT_RADIUS_SET, 1);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS, BORDER_BOTTOM_RIGHT_RADIUS_SET, 2);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS, BORDER_BOTTOM_LEFT_RADIUS_SET, 1);
		break;
	case 4:
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_LEFT_RADIUS, BORDER_TOP_LEFT_RADIUS_SET, 0);
		APPEND_RADIUS(CSS_PROP_BORDER_TOP_RIGHT_RADIUS, BORDER_TOP_RIGHT_RADIUS_SET, 1);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS, BORDER_BOTTOM_RIGHT_RADIUS_SET, 2);
		APPEND_RADIUS(CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS, BORDER_BOTTOM_LEFT_RADIUS_SET, 3);
		break;
	default:
		error = CSS_INVALID;
		break;
	}

	if (error != CSS_OK) {
		*ctx = orig_ctx;
	}

	return error;
}

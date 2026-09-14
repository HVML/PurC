#include <strings.h>
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

static bool tr_char(const css_token *t, char ch)
{
	return t && t->type == CSS_TOKEN_CHAR && t->data.len == 1 &&
			t->data.data[0] == (uint8_t)ch;
}

static bool tr_name(const css_token *t, const char *name)
{
	return t && t->idata && strcasecmp(lwc_string_data(t->idata), name) == 0;
}

static css_error tr_number(css_language *c, const parserutils_vector *v,
		int *ctx, css_style *result, css_fixed *value, uint32_t *unit)
{
	const css_token *t;
	size_t consumed = 0;
	int orig = *ctx;
	consumeWhitespace(v, ctx);
	t = parserutils_vector_peek(v, *ctx);
	if (t && t->type == CSS_TOKEN_FUNCTION) {
		css_calc_node *expr = NULL;
		if (css__parse_calc_function(c, v, ctx, &expr) != CSS_OK) goto bad;
		*value = css__stylesheet_style_store_calc(result, expr);
		*unit = UNIT_CALC;
		return CSS_OK;
	}
	t = parserutils_vector_iterate(v, ctx);
	if (!t || t->type != CSS_TOKEN_NUMBER) goto bad;
	*value = css__number_from_lwc_string(t->idata, false, &consumed);
	if (consumed != lwc_string_length(t->idata)) goto bad;
	*unit = UNIT_PX; /* ignored for a scalar */
	return CSS_OK;
bad:
	*ctx = orig;
	return CSS_INVALID;
}

static css_error tr_arg(css_language *c, const parserutils_vector *v,
		int *ctx, css_style *result, bool scalar, uint32_t default_unit,
		css_fixed *value, uint32_t *unit)
{
	if (scalar)
		return tr_number(c, v, ctx, result, value, unit);

	/* SVG transform presentation attributes use unitless user coordinates
	 * (translate(10 20), rotate(30 10 20)).  They are fed through the CSS
	 * cascade, so accept a bare number here and give it the function's
	 * default unit.  Dimension, percentage and calc() values continue down
	 * the normal CSS parser path. */
	int orig = *ctx;
	consumeWhitespace(v, ctx);
	const css_token *t = parserutils_vector_peek(v, *ctx);
	if (t && t->type == CSS_TOKEN_NUMBER) {
		size_t consumed = 0;
		parserutils_vector_iterate(v, ctx);
		*value = css__number_from_lwc_string(t->idata, false, &consumed);
		if (consumed == lwc_string_length(t->idata)) {
			*unit = default_unit;
			return CSS_OK;
		}
	}
	*ctx = orig;
	return css__parse_unit_specifier(c, v, ctx, default_unit,
			value, unit, result);
}

static css_error tr_append(css_style *style, uint32_t type, uint32_t nargs,
		const css_fixed *values, const uint32_t *units)
{
	css_error e = css__stylesheet_style_append(style, type);
	if (e == CSS_OK) e = css__stylesheet_style_append(style, nargs);
	for (uint32_t i = 0; e == CSS_OK && i < nargs; i++) {
		e = css__stylesheet_style_append(style, values[i]);
		if (e == CSS_OK) e = css__stylesheet_style_append(style, units[i]);
	}
	return e;
}

css_error css__parse_transform_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int np)
{
	int orig = *ctx;
	const css_token *t;
	uint32_t count = 0;
	css_style *tmp = NULL;
	css_error e;
	(void)np;

	consumeWhitespace(vector, ctx);
	t = parserutils_vector_peek(vector, *ctx);
	if (t && t->type == CSS_TOKEN_IDENT && tr_name(t, "none")) {
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);
		t = parserutils_vector_peek(vector, *ctx);
		if (t != NULL && !css__parse_is_important_boundary(t)) goto bad;
		return css__stylesheet_style_appendOPV(result, CSS_PROP_TRANSFORM, 0,
				TRANSFORM_NONE);
	}
	if (css__stylesheet_style_create(c->sheet, &tmp) != CSS_OK) goto bad;

	while (true) {
		uint32_t type, min_args, max_args, nargs = 0, default_unit = UNIT_PX;
		bool scalar = false;
		css_fixed values[6] = { 0 };
		uint32_t units[6] = { 0 };
		consumeWhitespace(vector, ctx);
		t = parserutils_vector_peek(vector, *ctx);
		if (t == NULL || css__parse_is_important_boundary(t)) break;
		parserutils_vector_iterate(vector, ctx);
		if (t->type != CSS_TOKEN_FUNCTION) goto bad;
		if (tr_name(t,"matrix")) { type=CSS_TRANSFORM_FUNCTION_MATRIX; min_args=max_args=6; scalar=true; }
		else if (tr_name(t,"translate")) { type=CSS_TRANSFORM_FUNCTION_TRANSLATE; min_args=1; max_args=2; }
		else if (tr_name(t,"translatex")) { type=CSS_TRANSFORM_FUNCTION_TRANSLATE_X; min_args=max_args=1; }
		else if (tr_name(t,"translatey")) { type=CSS_TRANSFORM_FUNCTION_TRANSLATE_Y; min_args=max_args=1; }
		else if (tr_name(t,"scale")) { type=CSS_TRANSFORM_FUNCTION_SCALE; min_args=1; max_args=2; scalar=true; }
		else if (tr_name(t,"scalex")) { type=CSS_TRANSFORM_FUNCTION_SCALE_X; min_args=max_args=1; scalar=true; }
		else if (tr_name(t,"scaley")) { type=CSS_TRANSFORM_FUNCTION_SCALE_Y; min_args=max_args=1; scalar=true; }
		else if (tr_name(t,"rotate")) { type=CSS_TRANSFORM_FUNCTION_ROTATE; min_args=1; max_args=3; default_unit=UNIT_DEG; }
		else if (tr_name(t,"skew")) { type=CSS_TRANSFORM_FUNCTION_SKEW; min_args=1; max_args=2; default_unit=UNIT_DEG; }
		else if (tr_name(t,"skewx")) { type=CSS_TRANSFORM_FUNCTION_SKEW_X; min_args=max_args=1; default_unit=UNIT_DEG; }
		else if (tr_name(t,"skewy")) { type=CSS_TRANSFORM_FUNCTION_SKEW_Y; min_args=max_args=1; default_unit=UNIT_DEG; }
		else goto bad; /* 3D and unknown functions are deliberately rejected. */

		while (nargs < max_args) {
			consumeWhitespace(vector, ctx);
			t = parserutils_vector_peek(vector, *ctx);
			if (tr_char(t, ')')) break;
			if (nargs && tr_char(t, ',')) {
				parserutils_vector_iterate(vector, ctx);
				consumeWhitespace(vector, ctx);
			}
			/* SVG rotate(angle cx cy): the first argument is an angle and the
			 * optional centre arguments are user-coordinate lengths. */
			uint32_t arg_unit = (type == CSS_TRANSFORM_FUNCTION_ROTATE && nargs > 0)
					? UNIT_PX : default_unit;
			e = tr_arg(c, vector, ctx, result, scalar, arg_unit,
					&values[nargs], &units[nargs]);
			if (e != CSS_OK) goto bad;
			nargs++;
		}
		if (nargs < min_args) goto bad;
		if (type == CSS_TRANSFORM_FUNCTION_ROTATE && nargs == 2) goto bad;
		consumeWhitespace(vector, ctx);
		if (!tr_char(parserutils_vector_iterate(vector, ctx), ')')) goto bad;
		e = tr_append(tmp, type, nargs, values, units);
		if (e != CSS_OK) goto bad;
		count++;
	}
	if (!count) goto bad;
	e = css__stylesheet_style_appendOPV(result, CSS_PROP_TRANSFORM, 0,
			TRANSFORM_LIST);
	if (e == CSS_OK) e = css__stylesheet_style_append(result, count);
	if (e == CSS_OK) e = css__stylesheet_merge_style(result, tmp);
	css__stylesheet_style_destroy(tmp);
	return e;
bad:
	if (tmp) css__stylesheet_style_destroy(tmp);
	*ctx = orig;
	return CSS_INVALID;
}

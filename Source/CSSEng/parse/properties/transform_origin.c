#include <strings.h>
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

/* axis: -1 length, 0 horizontal keyword, 1 vertical keyword, 2 center */
static css_error origin_value(css_language *c, const parserutils_vector *v,
        int *ctx, css_style *result, css_fixed *value, uint32_t *unit,
        int *axis)
{
    int orig = *ctx;
    const css_token *t;
    consumeWhitespace(v, ctx);
    t = parserutils_vector_peek(v, *ctx);
    *axis = -1;
    if (t && t->type == CSS_TOKEN_IDENT && t->idata) {
        const char *s = lwc_string_data(t->idata);
        if (!strcasecmp(s, "left")) { *value = 0; *axis = 0; }
        else if (!strcasecmp(s, "right")) { *value = INTTOFIX(100); *axis = 0; }
        else if (!strcasecmp(s, "top")) { *value = 0; *axis = 1; }
        else if (!strcasecmp(s, "bottom")) { *value = INTTOFIX(100); *axis = 1; }
        else if (!strcasecmp(s, "center")) { *value = INTTOFIX(50); *axis = 2; }
        else goto length;
        *unit = UNIT_PCT;
        parserutils_vector_iterate(v, ctx);
        return CSS_OK;
    }
length:
    if (css__parse_unit_specifier(c, v, ctx, UNIT_PX, value, unit,
            result) == CSS_OK) return CSS_OK;
    *ctx = orig;
    return CSS_INVALID;
}

css_error css__parse_transform_origin_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np)
{
    int orig = *ctx;
    css_fixed a, b = INTTOFIX(50), x, y;
    uint32_t au, bu = UNIT_PCT, xu, yu;
    int aa, ba = 2;
    const css_token *t;
    css_error e;
    (void)np;
    if (origin_value(c, vector, ctx, result, &a, &au, &aa) != CSS_OK)
        goto bad;
    consumeWhitespace(vector, ctx);
    t = parserutils_vector_peek(vector, *ctx);
    if (t != NULL && !css__parse_is_important_boundary(t) &&
            origin_value(c, vector, ctx, result,
            &b, &bu, &ba) != CSS_OK) goto bad;
    consumeWhitespace(vector, ctx);
    t = parserutils_vector_peek(vector, *ctx);
    if (t != NULL && !css__parse_is_important_boundary(t)) goto bad;

    if (aa == 1) { y = a; yu = au; x = b; xu = bu; }
    else { x = a; xu = au; y = b; yu = bu; }
    if ((aa == 0 && ba == 0) || (aa == 1 && ba == 1) ||
            (aa == -1 && ba == 0))
        goto bad;
    e = css__stylesheet_style_appendOPV(result, CSS_PROP_TRANSFORM_ORIGIN,
            0, TRANSFORM_ORIGIN_SET);
    if (e == CSS_OK) e = css__stylesheet_style_vappend(result, 4,
            x, xu, y, yu);
    return e;
bad:
    *ctx = orig;
    return CSS_INVALID;
}

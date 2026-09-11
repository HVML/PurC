/* CSS aspect-ratio parser. */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

static bool parse_positive_number(const css_token *token, css_fixed *value)
{
    size_t consumed = 0;

    if (token == NULL || token->type != CSS_TOKEN_NUMBER)
        return false;

    *value = css__number_from_lwc_string(token->idata, false, &consumed);
    return consumed == lwc_string_length(token->idata) && *value > 0;
}

css_error css__parse_aspect_ratio_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int op)
{
    int orig_ctx = *ctx;
    const css_token *token;
    css_fixed numerator, denominator = INTTOFIX(1);
    css_error error;
    bool match;

    (void)op;
    token = parserutils_vector_iterate(vector, ctx);
    if (token == NULL)
        goto invalid;

    if (token->type == CSS_TOKEN_IDENT &&
            lwc_string_caseless_isequal(token->idata, c->strings[INHERIT],
                    &match) == lwc_error_ok && match) {
        return css_stylesheet_style_inherit(result, CSS_PROP_ASPECT_RATIO);
    }

    if (token->type == CSS_TOKEN_IDENT &&
            lwc_string_caseless_isequal(token->idata, c->strings[AUTO],
                    &match) == lwc_error_ok && match) {
        return css__stylesheet_style_appendOPV(result,
                CSS_PROP_ASPECT_RATIO, 0, ASPECT_RATIO_AUTO);
    }

    if (!parse_positive_number(token, &numerator))
        goto invalid;

    consumeWhitespace(vector, ctx);
    token = parserutils_vector_peek(vector, *ctx);
    if (token != NULL && token->type == CSS_TOKEN_CHAR &&
            tokenIsChar(token, '/')) {
        parserutils_vector_iterate(vector, ctx);
        consumeWhitespace(vector, ctx);
        token = parserutils_vector_iterate(vector, ctx);
        if (!parse_positive_number(token, &denominator))
            goto invalid;
    }

    error = css__stylesheet_style_appendOPV(result,
            CSS_PROP_ASPECT_RATIO, 0, ASPECT_RATIO_SET);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(result, numerator);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(result, denominator);
    if (error != CSS_OK)
        *ctx = orig_ctx;
    return error;

invalid:
    *ctx = orig_ctx;
    return CSS_INVALID;
}

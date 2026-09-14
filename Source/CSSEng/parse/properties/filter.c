/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *          http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2021 ~ 2026 Beijing FMSoft Technologies Co., Ltd.
 */

#include <strings.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

static bool filter_name(const css_token *token, const char *name)
{
    return token != NULL && token->idata != NULL &&
            strcasecmp(lwc_string_data(token->idata), name) == 0;
}

static bool filter_close(const css_token *token)
{
    return token != NULL && tokenIsChar(token, ')');
}

static css_error filter_append_value(css_style *style, uint32_t type,
        css_fixed value, uint32_t unit)
{
    css_error error = css__stylesheet_style_append(style, type);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(style, value);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(style, unit);
    return error;
}

static css_error filter_parse_value(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *style,
        uint32_t default_unit, bool allow_percentage, bool allow_angle,
        bool non_negative, css_fixed *value, uint32_t *unit)
{
    int value_ctx = *ctx;
    consumeWhitespace(vector, &value_ctx);
    const css_token *token = parserutils_vector_peek(vector, value_ctx);
    if (allow_percentage && token != NULL &&
            token->type == CSS_TOKEN_NUMBER) {
        size_t consumed = 0;
        parserutils_vector_iterate(vector, &value_ctx);
        *value = css__number_from_lwc_string(token->idata, false, &consumed);
        if (consumed != lwc_string_length(token->idata) ||
                (non_negative && *value < 0))
            return CSS_INVALID;
        *unit = UNIT_NUMBER;
        *ctx = value_ctx;
        return CSS_OK;
    }
    if (!allow_percentage && token != NULL &&
            token->type == CSS_TOKEN_NUMBER) {
        size_t consumed = 0;
        css_fixed number = css__number_from_lwc_string(token->idata, false,
                &consumed);
        if (consumed != lwc_string_length(token->idata) || number != 0)
            return CSS_INVALID;
    }
    css_error error = css__parse_unit_specifier(c, vector, &value_ctx,
            default_unit, value, unit, style);
    if (error != CSS_OK)
        return error;

    if (*unit != UNIT_CALC) {
        if (allow_angle) {
            if ((*unit & UNIT_ANGLE) == 0)
                return CSS_INVALID;
        } else if (allow_percentage) {
            /* Unitless numbers are handled above.  A dimension reaching
             * this branch is valid for scalar filters only as a percent. */
            if (*unit != UNIT_PCT)
                return CSS_INVALID;
        } else {
            /* Length units occupy the contiguous UNIT_PX..UNIT_Q range.
             * Reject flex, resolution, percentage, angle, time and freq. */
            if (*unit > UNIT_Q)
                return CSS_INVALID;
        }
        if (non_negative && *value < 0)
            return CSS_INVALID;
    }

    *ctx = value_ctx;
    return CSS_OK;
}

static css_error filter_parse_single_value(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *style,
        uint32_t type, uint32_t default_unit, bool allow_percentage,
        bool allow_angle, bool non_negative)
{
    css_fixed value;
    uint32_t unit;
    consumeWhitespace(vector, ctx);
    if (filter_close(parserutils_vector_peek(vector, *ctx))) {
        parserutils_vector_iterate(vector, ctx);
        value = type == CSS_FILTER_FUNCTION_BLUR ||
                type == CSS_FILTER_FUNCTION_HUE_ROTATE ? 0 : INTTOFIX(1);
        unit = default_unit;
        return filter_append_value(style, type, value, unit);
    }
    css_error error = filter_parse_value(c, vector, ctx, style, default_unit,
            allow_percentage, allow_angle, non_negative, &value, &unit);
    if (error != CSS_OK)
        return error;
    if (unit != UNIT_CALC && (type == CSS_FILTER_FUNCTION_GRAYSCALE ||
            type == CSS_FILTER_FUNCTION_INVERT ||
            type == CSS_FILTER_FUNCTION_OPACITY ||
            type == CSS_FILTER_FUNCTION_SEPIA)) {
        css_fixed maximum = unit == UNIT_PCT ? INTTOFIX(100) : INTTOFIX(1);
        if (value > maximum)
            value = maximum;
    }
    consumeWhitespace(vector, ctx);
    if (!filter_close(parserutils_vector_iterate(vector, ctx)))
        return CSS_INVALID;
    return filter_append_value(style, type, value, unit);
}

static css_error filter_parse_drop_shadow(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *style)
{
    css_fixed lengths[3] = { 0, 0, 0 };
    uint32_t units[3] = { UNIT_PX, UNIT_PX, UNIT_PX };
    uint32_t length_count = 0;
    css_color color = 0;
    bool has_color = false;
    bool current_color = true;

    while (true) {
        const css_token *token;
        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (filter_close(token)) {
            parserutils_vector_iterate(vector, ctx);
            break;
        }
        if (token == NULL || tokenIsChar(token, ','))
            return CSS_INVALID;

        if (!has_color && (token->type == CSS_TOKEN_IDENT ||
                token->type == CSS_TOKEN_HASH ||
                token->type == CSS_TOKEN_FUNCTION)) {
            int color_ctx = *ctx;
            uint16_t color_type;
            if (css__parse_colour_specifier(c, vector, &color_ctx,
                    &color_type, &color) == CSS_OK) {
                has_color = true;
                current_color = color_type == COLOR_CURRENT_COLOR;
                *ctx = color_ctx;
                continue;
            }
        }

        if (length_count >= 3)
            return CSS_INVALID;
        css_error error = filter_parse_value(c, vector, ctx, style, UNIT_PX,
                false, false, length_count == 2,
                &lengths[length_count], &units[length_count]);
        if (error != CSS_OK)
            return error;
        length_count++;
    }

    if (length_count < 2)
        return CSS_INVALID;

    css_error error = css__stylesheet_style_append(style,
            CSS_FILTER_FUNCTION_DROP_SHADOW);
    if (error == CSS_OK)
        error = css__stylesheet_style_vappend(style, 6,
                lengths[0], units[0], lengths[1], units[1],
                lengths[2], units[2]);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(style, color);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(style, current_color ? 1 : 0);
    return error;
}

css_error css__parse_filter_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np)
{
    int orig_ctx = *ctx;
    const css_token *token;
    css_style *tmp = NULL;
    uint32_t count = 0;
    css_error error = CSS_INVALID;
    bool match = false;
    bool has_url = false;
    (void)np;

    consumeWhitespace(vector, ctx);
    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL)
        goto invalid;

    if (token->type == CSS_TOKEN_IDENT &&
            lwc_string_caseless_isequal(token->idata, c->strings[INHERIT],
                    &match) == lwc_error_ok && match) {
        parserutils_vector_iterate(vector, ctx);
        return css_stylesheet_style_inherit(result, CSS_PROP_FILTER);
    }
    if (token->type == CSS_TOKEN_IDENT &&
            lwc_string_caseless_isequal(token->idata, c->strings[NONE],
                    &match) == lwc_error_ok && match) {
        parserutils_vector_iterate(vector, ctx);
        return css__stylesheet_style_appendOPV(result, CSS_PROP_FILTER, 0,
                FILTER_NONE);
    }

    error = css__stylesheet_style_create(c->sheet, &tmp);
    if (error != CSS_OK)
        goto invalid;

    while (true) {
        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL || css__parse_is_important_boundary(token))
            break;
        parserutils_vector_iterate(vector, ctx);
        if (++count > CSS_FILTER_MAX_FUNCTIONS)
            goto invalid;

        if (token->type == CSS_TOKEN_URI) {
            if (count != 1)
                goto invalid;
            has_url = true;
            lwc_string *uri = NULL;
            uint32_t string_number;
            error = c->sheet->resolve(c->sheet->resolve_pw, c->sheet->url,
                    token->idata, &uri);
            if (error != CSS_OK) {
                css__stylesheet_style_destroy(tmp);
                *ctx = orig_ctx;
                return error;
            }
            /* string_add consumes the uri reference on both success and
             * failure; do not unref it again on the error path. */
            error = css__stylesheet_string_add(c->sheet, uri, &string_number);
            if (error != CSS_OK) {
                css__stylesheet_style_destroy(tmp);
                *ctx = orig_ctx;
                return error;
            }
            if (error == CSS_OK)
                error = css__stylesheet_style_append(tmp,
                        CSS_FILTER_FUNCTION_URL);
            if (error == CSS_OK)
                error = css__stylesheet_style_append(tmp, string_number);
        } else if (token->type == CSS_TOKEN_FUNCTION) {
            if (has_url)
                goto invalid;
            if (filter_name(token, "blur"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_BLUR, UNIT_PX, false, false, true);
            else if (filter_name(token, "brightness"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_BRIGHTNESS, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "contrast"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_CONTRAST, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "grayscale"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_GRAYSCALE, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "hue-rotate"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_HUE_ROTATE, UNIT_DEG, false, true, false);
            else if (filter_name(token, "invert"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_INVERT, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "opacity"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_OPACITY, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "saturate"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_SATURATE, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "sepia"))
                error = filter_parse_single_value(c, vector, ctx, tmp,
                        CSS_FILTER_FUNCTION_SEPIA, UNIT_NUMBER, true, false, true);
            else if (filter_name(token, "drop-shadow"))
                error = filter_parse_drop_shadow(c, vector, ctx, tmp);
            else
                error = CSS_INVALID;
        } else {
            error = CSS_INVALID;
        }
        if (error != CSS_OK)
            goto invalid;
    }

    if (count == 0)
        goto invalid;
    error = css__stylesheet_style_appendOPV(result, CSS_PROP_FILTER, 0,
            FILTER_LIST);
    if (error == CSS_OK)
        error = css__stylesheet_style_append(result, count);
    if (error == CSS_OK)
        error = css__stylesheet_merge_style(result, tmp);
    css__stylesheet_style_destroy(tmp);
    return error;

invalid:
    if (tmp != NULL)
        css__stylesheet_style_destroy(tmp);
    *ctx = orig_ctx;
    return error == CSS_NOMEM ? error : CSS_INVALID;
}

/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2023 Beijing FMSoft Technologies Co., Ltd.
 */

#include <assert.h>
#include <string.h>
#include <stdlib.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"
#include "utils/utils.h"

/* ================================================================== */
/* Gradient function name detection                                    */
/* ================================================================== */

static bool is_gradient_function(const css_token *token,
        css_gradient_type *grad_type, bool *repeating)
{
    if (token == NULL || token->type != CSS_TOKEN_FUNCTION)
        return false;

    *repeating = false;

    const char *name = lwc_string_data(token->idata);
    size_t len = lwc_string_length(token->idata);

    if (len > 20 && strncmp(name, "repeating-", 10) == 0) {
        *repeating = true;
        name += 10;
        len -= 10;
    }

    if (len == 16 && strncmp(name, "linear-gradient(", 16) == 0) {
        *grad_type = CSS_GRADIENT_TYPE_LINEAR;
        return true;
    }
    if (len == 16 && strncmp(name, "radial-gradient(", 16) == 0) {
        *grad_type = CSS_GRADIENT_TYPE_RADIAL;
        return true;
    }
    if (len == 15 && strncmp(name, "conic-gradient(", 15) == 0) {
        *grad_type = CSS_GRADIENT_TYPE_CONIC;
        return true;
    }
    if (len == 15 && strncmp(name, "linear-gradient", 15) == 0) {
        *grad_type = CSS_GRADIENT_TYPE_LINEAR;
        return true;
    }
    if (len == 15 && strncmp(name, "radial-gradient", 15) == 0) {
        *grad_type = CSS_GRADIENT_TYPE_RADIAL;
        return true;
    }
    if (len == 14 && strncmp(name, "conic-gradient", 14) == 0) {
        *grad_type = CSS_GRADIENT_TYPE_CONIC;
        return true;
    }

    return false;
}

#define GRADIENT_MAX_STOPS 128

/* ================================================================== */
/* Token-level helpers                                                 */
/* ================================================================== */

static bool token_is_ident(const css_token *token, const char *str)
{
    if (token == NULL || token->type != CSS_TOKEN_IDENT)
        return false;
    /* Use lwc_string_caseless_isequal via direct comparison.
     * We can't use caseless here easily, so we compare the data directly.
     * CSS gradient keywords are case-insensitive per spec. */
    size_t len = strlen(str);
    if (lwc_string_length(token->idata) != len)
        return false;
    return (strncasecmp(lwc_string_data(token->idata), str, len) == 0);
}

static bool token_is_math_function(const css_token *token)
{
    if (token == NULL || token->type != CSS_TOKEN_FUNCTION)
        return false;
    const char *name = lwc_string_data(token->idata);
    size_t len = lwc_string_length(token->idata);
    return (len >= 4 && strncasecmp(name, "calc", 4) == 0) ||
           (len >= 3 && strncasecmp(name, "min", 3) == 0) ||
           (len >= 3 && strncasecmp(name, "max", 3) == 0) ||
           (len >= 5 && strncasecmp(name, "clamp", 5) == 0);
}

static css_unit gradient_public_unit(uint32_t unit)
{
    switch (unit) {
    case UNIT_EX: return CSS_UNIT_EX;
    case UNIT_EM: return CSS_UNIT_EM;
    case UNIT_IN: return CSS_UNIT_IN;
    case UNIT_CM: return CSS_UNIT_CM;
    case UNIT_MM: return CSS_UNIT_MM;
    case UNIT_PT: return CSS_UNIT_PT;
    case UNIT_PC: return CSS_UNIT_PC;
    case UNIT_CAP: return CSS_UNIT_CAP;
    case UNIT_CH: return CSS_UNIT_CH;
    case UNIT_IC: return CSS_UNIT_IC;
    case UNIT_REM: return CSS_UNIT_REM;
    case UNIT_LH: return CSS_UNIT_LH;
    case UNIT_RLH: return CSS_UNIT_RLH;
    case UNIT_VH: return CSS_UNIT_VH;
    case UNIT_VW: return CSS_UNIT_VW;
    case UNIT_VI: return CSS_UNIT_VI;
    case UNIT_VB: return CSS_UNIT_VB;
    case UNIT_VMIN: return CSS_UNIT_VMIN;
    case UNIT_VMAX: return CSS_UNIT_VMAX;
    case UNIT_Q: return CSS_UNIT_Q;
    case UNIT_PCT: return CSS_UNIT_PCT;
    case UNIT_DEG: return CSS_UNIT_DEG;
    case UNIT_GRAD: return CSS_UNIT_GRAD;
    case UNIT_RAD: return CSS_UNIT_RAD;
    case UNIT_TURN: return CSS_UNIT_TURN;
    case UNIT_CALC: return CSS_UNIT_CALC;
    default: return CSS_UNIT_PX;
    }
}

/* ================================================================== */
/* Sub-parameter parsers: angle, position, side-or-corner              */
/* ================================================================== */

/* Parse an <angle> value. On entry, peek token should be NUMBER + DIMENSION
 * with an angle unit. Returns CSS_OK and advances ctx on success. */
static css_error parse_angle(css_language *c,
        const parserutils_vector *vector, int *ctx,
        int32_t *angle_out, uint32_t *unit_out)
{
    int orig_ctx = *ctx;
    const css_token *token;

    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL || token->type != CSS_TOKEN_DIMENSION)
        return CSS_INVALID;

    /* Use the dimension's value and unit */
    css_fixed val = 0;
    uint32_t unit = 0;
    css_error err = css__parse_unit_specifier(c, vector, ctx,
            UNIT_DEG, &val, &unit, NULL);
    if (err != CSS_OK || !(unit & UNIT_ANGLE)) {
        *ctx = orig_ctx;
        return CSS_INVALID;
    }

    *angle_out = val;
    /* Convert internal UNIT_* to public CSS_UNIT_* */
    if (unit == UNIT_DEG)
        *unit_out = CSS_UNIT_DEG;
    else if (unit == UNIT_GRAD)
        *unit_out = CSS_UNIT_GRAD;
    else if (unit == UNIT_RAD)
        *unit_out = CSS_UNIT_RAD;
    else if (unit == UNIT_TURN)
        *unit_out = CSS_UNIT_TURN;
    else
        *unit_out = CSS_UNIT_DEG;

    return CSS_OK;
}

/* Parse the position part "at <x> <y>".
 * <x> and <y> are each a percentage or length. */
static css_error parse_position(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result,
        css_fixed *x_out, uint32_t *x_unit_out,
        uint8_t *x_anchor_out, css_fixed *y_out, uint32_t *y_unit_out,
        uint8_t *y_anchor_out)
{
    int orig_ctx = *ctx;
    const css_token *token;

    consumeWhitespace(vector, ctx);
    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL || !token_is_ident(token, "at"))
        return CSS_INVALID;
    parserutils_vector_iterate(vector, ctx);

    *x_out = *y_out = 0;
    *x_unit_out = *y_unit_out = CSS_UNIT_PX;
    *x_anchor_out = *y_anchor_out = CSS_GRADIENT_POSITION_CENTER;
    bool have_x = false, have_y = false;

    for (unsigned i = 0; i < 2; i++) {
        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL)
            break;

        if (token_is_ident(token, "left") || token_is_ident(token, "right")) {
            if (have_x) { *ctx = orig_ctx; return CSS_INVALID; }
            *x_anchor_out = token_is_ident(token, "right")
                    ? CSS_GRADIENT_POSITION_END : CSS_GRADIENT_POSITION_START;
            have_x = true;
            parserutils_vector_iterate(vector, ctx);
            continue;
        }
        if (token_is_ident(token, "top") || token_is_ident(token, "bottom")) {
            if (have_y) { *ctx = orig_ctx; return CSS_INVALID; }
            *y_anchor_out = token_is_ident(token, "bottom")
                    ? CSS_GRADIENT_POSITION_END : CSS_GRADIENT_POSITION_START;
            have_y = true;
            parserutils_vector_iterate(vector, ctx);
            continue;
        }
        if (token_is_ident(token, "center")) {
            if (!have_x) have_x = true;
            else if (!have_y) have_y = true;
            else { *ctx = orig_ctx; return CSS_INVALID; }
            parserutils_vector_iterate(vector, ctx);
            continue;
        }

        if (token->type == CSS_TOKEN_PERCENTAGE ||
                token->type == CSS_TOKEN_DIMENSION ||
                token->type == CSS_TOKEN_NUMBER ||
                token->type == CSS_TOKEN_FUNCTION) {
            css_fixed value = 0;
            uint32_t unit = 0;
            int value_ctx = *ctx;
            if (token->type == CSS_TOKEN_NUMBER) {
                size_t consumed = 0;
                value = css__number_from_lwc_string(token->idata, false,
                        &consumed);
                if (value != 0) { *ctx = orig_ctx; return CSS_INVALID; }
                parserutils_vector_iterate(vector, &value_ctx);
                unit = UNIT_PX;
            } else if (css__parse_unit_specifier(c, vector, &value_ctx,
                        token->type == CSS_TOKEN_PERCENTAGE ? UNIT_PCT : UNIT_PX,
                        &value, &unit, result) != CSS_OK) {
                *ctx = orig_ctx;
                return CSS_INVALID;
            }
            *ctx = value_ctx;
            if (!have_x) {
                *x_out = value; *x_unit_out = gradient_public_unit(unit);
                *x_anchor_out = CSS_GRADIENT_POSITION_START; have_x = true;
            } else if (!have_y) {
                *y_out = value; *y_unit_out = gradient_public_unit(unit);
                *y_anchor_out = CSS_GRADIENT_POSITION_START; have_y = true;
            } else { *ctx = orig_ctx; return CSS_INVALID; }
            continue;
        }
        break;
    }

    if (!have_x && !have_y) { *ctx = orig_ctx; return CSS_INVALID; }

    return CSS_OK;
}

/* ================================================================== */
/* Gradient-type-specific parameter parsers                            */
/* ================================================================== */

/* Parse linear-gradient parameters: [<angle> | to <side-or-corner>]?
 * Updates the gradient's angle and angle_unit fields. */
static css_error parse_linear_params(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_gradient *grad)
{
    const css_token *token;

    consumeWhitespace(vector, ctx);
    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL) return CSS_OK;

    /* Try <angle> = DIMENSION with angle unit */
    if (token->type == CSS_TOKEN_DIMENSION) {
        int32_t angle = 0;
        uint32_t unit = 0;
        css_error err = parse_angle(c, vector, ctx, &angle, &unit);
        if (err == CSS_OK) {
            grad->linear.angle = angle;
            grad->linear.angle_unit = unit;
            return CSS_OK;
        }
    }

    /* Try "to <side-or-corner>" */
    if (token_is_ident(token, "to")) {
        parserutils_vector_iterate(vector, ctx);
        consumeWhitespace(vector, ctx);

        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL) return CSS_INVALID;

        bool is_left = false, is_right = false;
        bool is_top = false, is_bottom = false;

        /* First keyword: left | right | top | bottom */
        if (token_is_ident(token, "left")) {
            parserutils_vector_iterate(vector, ctx);
            is_left = true;
        } else if (token_is_ident(token, "right")) {
            parserutils_vector_iterate(vector, ctx);
            is_right = true;
        } else if (token_is_ident(token, "top")) {
            parserutils_vector_iterate(vector, ctx);
            is_top = true;
        } else if (token_is_ident(token, "bottom")) {
            parserutils_vector_iterate(vector, ctx);
            is_bottom = true;
        } else {
            return CSS_INVALID;
        }

        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);

        /* Second keyword (optional): the other axis */
        if (!is_left && !is_right && (token_is_ident(token, "left") ||
                    token_is_ident(token, "right"))) {
            parserutils_vector_iterate(vector, ctx);
            if (token_is_ident(token, "left"))
                is_left = true;
            else
                is_right = true;
        } else if (!is_top && !is_bottom && (token_is_ident(token, "top") ||
                    token_is_ident(token, "bottom"))) {
            parserutils_vector_iterate(vector, ctx);
            if (token_is_ident(token, "top"))
                is_top = true;
            else
                is_bottom = true;
        }

        /* Compute angle from side-or-corner */
        if (is_top && is_left) {
            grad->linear.angle = INTTOFIX(315);  /* to top left */
        } else if (is_top && is_right) {
            grad->linear.angle = INTTOFIX(45);   /* to top right */
        } else if (is_bottom && is_left) {
            grad->linear.angle = INTTOFIX(225);  /* to bottom left */
        } else if (is_bottom && is_right) {
            grad->linear.angle = INTTOFIX(135);  /* to bottom right */
        } else if (is_left) {
            grad->linear.angle = INTTOFIX(270);  /* to left */
        } else if (is_right) {
            grad->linear.angle = INTTOFIX(90);   /* to right */
        } else if (is_top) {
            grad->linear.angle = 0;    /* to top */
        } else {
            grad->linear.angle = INTTOFIX(180);  /* to bottom (default) */
        }
        grad->linear.angle_unit = CSS_UNIT_DEG;
        return CSS_OK;
    }

    return CSS_OK;  /* No angle/direction specified, use defaults */
}

/* Parse radial-gradient parameters: [<shape> || <size>]? [at <position>]? */
static css_error parse_radial_params(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_gradient *grad, css_style *result)
{
    const css_token *token;

    while (true) {
        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL) return CSS_OK;

        /* Check if color stop list starts */
        if (token->type == CSS_TOKEN_CHAR && tokenIsChar(token, ')'))
            return CSS_OK;
        if (token->type == CSS_TOKEN_HASH ||
                (token->type == CSS_TOKEN_FUNCTION &&
                 !token_is_math_function(token))) {
            /* Looks like a color - stop pre-processing, let color parser
             * handle it */
            return CSS_OK;
        }

        if (token_is_ident(token, "circle")) {
            parserutils_vector_iterate(vector, ctx);
            grad->radial.shape = 0; /* circle */
        } else if (token_is_ident(token, "ellipse")) {
            parserutils_vector_iterate(vector, ctx);
            grad->radial.shape = 1; /* ellipse */
        } else if (token_is_ident(token, "closest-side")) {
            parserutils_vector_iterate(vector, ctx);
            grad->radial.size = 1;
        } else if (token_is_ident(token, "farthest-side")) {
            parserutils_vector_iterate(vector, ctx);
            grad->radial.size = 2;
        } else if (token_is_ident(token, "closest-corner")) {
            parserutils_vector_iterate(vector, ctx);
            grad->radial.size = 3;
        } else if (token_is_ident(token, "farthest-corner")) {
            parserutils_vector_iterate(vector, ctx);
            grad->radial.size = 0; /* default */
        } else if (token->type == CSS_TOKEN_DIMENSION ||
                token->type == CSS_TOKEN_PERCENTAGE ||
                token->type == CSS_TOKEN_FUNCTION) {
            /* Explicit size: <length-percentage> [<length-percentage>]? */
            css_fixed val = 0;
            uint32_t unit = 0;
            int size_ctx = *ctx;
            css_error err = css__parse_unit_specifier(c, vector, &size_ctx,
                    UNIT_PX, &val, &unit, result);
            if (err != CSS_OK) {
                return CSS_OK; /* let color parser handle it */
            }
            *ctx = size_ctx;

            grad->radial.size_x = val;
            grad->radial.size_x_unit = gradient_public_unit(unit);
            grad->radial.size_y_unit = grad->radial.size_x_unit;
            grad->radial.shape = 0; /* circle (default when one value) */

            /* Try second value */
            consumeWhitespace(vector, ctx);
            token = parserutils_vector_peek(vector, *ctx);
            if (token != NULL && (token->type == CSS_TOKEN_DIMENSION ||
                    token->type == CSS_TOKEN_PERCENTAGE ||
                    token->type == CSS_TOKEN_FUNCTION)) {
                int second_ctx = *ctx;
                err = css__parse_unit_specifier(c, vector, &second_ctx,
                        UNIT_PX, &val, &unit, result);
                if (err == CSS_OK) {
                    *ctx = second_ctx;
                    grad->radial.size_y = val;
                    grad->radial.size_y_unit = gradient_public_unit(unit);
                    grad->radial.shape = 1; /* ellipse */
                }
            }

            /* Continue loop to allow "at <position>" after size */
            continue;
        } else if (token_is_ident(token, "at")) {
            css_fixed x, y;
            uint32_t xu, yu;
            uint8_t xa, ya;
            css_error err = parse_position(c, vector, ctx, result,
                    &x, &xu, &xa, &y, &yu, &ya);
            if (err != CSS_OK)
                return err;
            grad->radial.pos_x = x;
            grad->radial.pos_y = y;
            grad->radial.pos_x_unit = xu;
            grad->radial.pos_y_unit = yu;
            grad->radial.pos_x_anchor = xa;
            grad->radial.pos_y_anchor = ya;
            return CSS_OK;
        } else {
            /* Unknown token - assume color stop list starts */
            return CSS_OK;
        }
    }
}

/* Parse conic-gradient parameters: [from <angle>]? [at <position>]? */
static css_error parse_conic_params(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_gradient *grad, css_style *result)
{
    const css_token *token;

    while (true) {
        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL) return CSS_OK;

        if (token->type == CSS_TOKEN_CHAR && tokenIsChar(token, ')'))
            return CSS_OK;
        if (token->type == CSS_TOKEN_HASH ||
                (token->type == CSS_TOKEN_FUNCTION &&
                 !token_is_math_function(token))) {
            return CSS_OK;
        }

        if (token_is_ident(token, "from")) {
            parserutils_vector_iterate(vector, ctx);
            consumeWhitespace(vector, ctx);
            int32_t angle;
            uint32_t unit;
            css_error err = parse_angle(c, vector, ctx, &angle, &unit);
            if (err != CSS_OK)
                return err;
            grad->conic.angle = angle;
            grad->conic.angle_unit = unit;
        } else if (token_is_ident(token, "at")) {
            css_fixed x, y;
            uint32_t xu, yu;
            uint8_t xa, ya;
            css_error err = parse_position(c, vector, ctx, result,
                    &x, &xu, &xa, &y, &yu, &ya);
            if (err != CSS_OK)
                return err;
            grad->conic.pos_x = x;
            grad->conic.pos_y = y;
            grad->conic.pos_x_unit = xu;
            grad->conic.pos_y_unit = yu;
            grad->conic.pos_x_anchor = xa;
            grad->conic.pos_y_anchor = ya;
            return CSS_OK;
        } else {
            return CSS_OK;
        }
    }
}

/* ================================================================== */
/* Color stop parsing                                                  */
/* ================================================================== */

static css_error parse_gradient_stop_position(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *result,
        css_fixed *value, uint32_t *unit)
{
    const css_token *token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL)
        return CSS_INVALID;

    if (token->type == CSS_TOKEN_NUMBER) {
        size_t consumed = 0;
        css_fixed number = css__number_from_lwc_string(token->idata, false,
                &consumed);
        if (consumed != lwc_string_length(token->idata) || number != 0)
            return CSS_INVALID;
        parserutils_vector_iterate(vector, ctx);
        *value = 0;
        *unit = CSS_UNIT_PX;
        return CSS_OK;
    }

    if (token->type != CSS_TOKEN_PERCENTAGE &&
            token->type != CSS_TOKEN_DIMENSION &&
            token->type != CSS_TOKEN_FUNCTION)
        return CSS_INVALID;

    int position_ctx = *ctx;
    css_fixed parsed = 0;
    uint32_t parsed_unit = 0;
    uint32_t default_unit = token->type == CSS_TOKEN_PERCENTAGE
            ? UNIT_PCT : UNIT_PX;
    css_error err = css__parse_unit_specifier(c, vector, &position_ctx,
            default_unit, &parsed, &parsed_unit, result);
    if (err != CSS_OK)
        return err;

    *ctx = position_ctx;
    *value = parsed;
    *unit = gradient_public_unit(parsed_unit);
    return CSS_OK;
}

static css_error parse_gradient_color_stops(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_gradient_stop *stops, uint32_t *num_stops,
        css_style *result)
{
    uint32_t count = 0;

    while (count < GRADIENT_MAX_STOPS) {
        consumeWhitespace(vector, ctx);

        const css_token *token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL) {
            return CSS_INVALID;
        }

        if (token->type == CSS_TOKEN_CHAR && tokenIsChar(token, ')')) {
            break;
        }

        if (token->type == CSS_TOKEN_CHAR && tokenIsChar(token, ',')) {
            parserutils_vector_iterate(vector, ctx);
            continue;
        }

        uint16_t color_value = 0;
        uint32_t color_color = 0;
        int color_ctx = *ctx;
        css_error err = css__parse_colour_specifier(c, vector, &color_ctx,
                &color_value, &color_color);
        if (err != CSS_OK) {
            css_fixed hint;
            uint32_t hint_unit;
            int hint_ctx = *ctx;
            if (count == 0 || stops[count - 1].has_hint ||
                    parse_gradient_stop_position(c, vector, &hint_ctx,
                        result, &hint, &hint_unit) != CSS_OK)
                return CSS_INVALID;
            *ctx = hint_ctx;
            stops[count - 1].hint = hint;
            stops[count - 1].hint_unit = hint_unit;
            stops[count - 1].has_hint = true;
            continue;
        }

        *ctx = color_ctx;

        stops[count].color = color_color;
        stops[count].has_position = false;
        stops[count].position = 0;
        stops[count].unit = CSS_UNIT_PCT;
        stops[count].has_second_position = false;
        stops[count].has_hint = false;

        for (unsigned position_index = 0; position_index < 2;
                position_index++) {
            consumeWhitespace(vector, ctx);
            int position_ctx = *ctx;
            css_fixed value;
            uint32_t unit;
            if (parse_gradient_stop_position(c, vector, &position_ctx,
                        result, &value, &unit) != CSS_OK)
                break;
            *ctx = position_ctx;
            if (position_index == 0) {
                stops[count].position = value;
                stops[count].unit = unit;
                stops[count].has_position = true;
            } else {
                stops[count].second_position = value;
                stops[count].second_unit = unit;
                stops[count].has_second_position = true;
            }
        }

        count++;
    }

    *num_stops = count;
    return CSS_OK;
}

/* ================================================================== */
/* Parse one gradient function into a css_gradient struct              */
/* ================================================================== */

static css_error parse_gradient_for_style(css_language *c,
        const css_token *func_token,
        const parserutils_vector *vector, int *ctx,
        css_gradient **out_grad,
        css_style *result)
{
    css_gradient_type grad_type;
    bool repeating = false;
    css_error err;

    if (!is_gradient_function(func_token, &grad_type, &repeating)) {
        return CSS_INVALID;
    }

    parserutils_vector_iterate(vector, ctx);

    /* Allocate and set defaults */
    css_gradient *grad = calloc(1, sizeof(css_gradient));
    if (grad == NULL) {
        return CSS_NOMEM;
    }
    grad->type = grad_type;

    /* Set type-specific defaults, then parse parameters */
    switch (grad_type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        grad->linear.angle = INTTOFIX(180);
        grad->linear.angle_unit = CSS_UNIT_DEG;
        grad->linear.repeating = repeating;
        err = parse_linear_params(c, vector, ctx, grad);
        break;
    case CSS_GRADIENT_TYPE_RADIAL:
        grad->radial.shape = 1;      /* ellipse */
        grad->radial.size = 0;       /* farthest-corner */
        grad->radial.pos_x = INTTOFIX(50);
        grad->radial.pos_y = INTTOFIX(50);
        grad->radial.pos_x_unit = CSS_UNIT_PCT;
        grad->radial.pos_y_unit = CSS_UNIT_PCT;
        grad->radial.pos_x_anchor = CSS_GRADIENT_POSITION_START;
        grad->radial.pos_y_anchor = CSS_GRADIENT_POSITION_START;
        grad->radial.size_x_unit = CSS_UNIT_PX;
        grad->radial.size_y_unit = CSS_UNIT_PX;
        grad->radial.repeating = repeating;
        err = parse_radial_params(c, vector, ctx, grad, result);
        break;
    case CSS_GRADIENT_TYPE_CONIC:
        grad->conic.angle = 0;
        grad->conic.angle_unit = CSS_UNIT_DEG;
        grad->conic.pos_x = INTTOFIX(50);
        grad->conic.pos_y = INTTOFIX(50);
        grad->conic.pos_x_unit = CSS_UNIT_PCT;
        grad->conic.pos_y_unit = CSS_UNIT_PCT;
        grad->conic.pos_x_anchor = CSS_GRADIENT_POSITION_START;
        grad->conic.pos_y_anchor = CSS_GRADIENT_POSITION_START;
        grad->conic.repeating = repeating;
        err = parse_conic_params(c, vector, ctx, grad, result);
        break;
    default:
        free(grad);
        return CSS_INVALID;
    }
    if (err != CSS_OK) {
        free(grad);
        return err;
    }

    /* Parse color stops */
    css_gradient_stop stops[GRADIENT_MAX_STOPS];
    memset(stops, 0, sizeof(stops));
    uint32_t num_stops = 0;
    err = parse_gradient_color_stops(c, vector, ctx,
            stops, &num_stops, result);
    if (err != CSS_OK) {
        free(grad);
        return err;
    }
    if (num_stops < 2) {
        free(grad);
        return CSS_INVALID;
    }

    /* Consume closing ')' if present */
    const css_token *token = parserutils_vector_peek(vector, *ctx);
    if (token != NULL && token->type == CSS_TOKEN_CHAR &&
            tokenIsChar(token, ')')) {
        parserutils_vector_iterate(vector, ctx);
    }

    /* Deep-copy stops into the gradient */
    css_gradient_stop *grad_stops = NULL;
    if (num_stops > 0) {
        grad_stops = calloc(num_stops, sizeof(css_gradient_stop));
        if (grad_stops == NULL) {
            free(grad);
            return CSS_NOMEM;
        }
        memcpy(grad_stops, stops, num_stops * sizeof(css_gradient_stop));
    }

    switch (grad_type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        grad->linear.stops = grad_stops;
        grad->linear.num_stops = num_stops;
        break;
    case CSS_GRADIENT_TYPE_RADIAL:
        grad->radial.stops = grad_stops;
        grad->radial.num_stops = num_stops;
        break;
    case CSS_GRADIENT_TYPE_CONIC:
        grad->conic.stops = grad_stops;
        grad->conic.num_stops = num_stops;
        break;
    default:
        free(grad_stops);
        free(grad);
        return CSS_INVALID;
    }

    *out_grad = grad;
    return CSS_OK;
}

/* ================================================================== */
/* Serialize one gradient layer to bytecode                            */
/* ================================================================== */

static css_error append_gradient_layer(css_style *result,
        const css_gradient *grad)
{
    css_error error;

    bool rep = false;
    switch (grad->type) {
    case CSS_GRADIENT_TYPE_LINEAR:  rep = grad->linear.repeating; break;
    case CSS_GRADIENT_TYPE_RADIAL:  rep = grad->radial.repeating; break;
    case CSS_GRADIENT_TYPE_CONIC:   rep = grad->conic.repeating;  break;
    default: break;
    }
    uint32_t type_word = ((uint32_t)grad->type & 0xFF)
            | (rep ? 0x100 : 0);
    error = css__stylesheet_style_append(result, (css_code_t)type_word);
    if (error != CSS_OK) return error;

    switch (grad->type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        error = css__stylesheet_style_vappend(result, 2,
                (css_code_t)grad->linear.angle,
                (css_code_t)grad->linear.angle_unit);
        break;
    case CSS_GRADIENT_TYPE_RADIAL:
        error = css__stylesheet_style_vappend(result, 12,
                (css_code_t)grad->radial.shape,
                (css_code_t)grad->radial.size,
                (css_code_t)grad->radial.pos_x,
                (css_code_t)grad->radial.pos_x_unit,
                (css_code_t)grad->radial.pos_y,
                (css_code_t)grad->radial.pos_y_unit,
                (css_code_t)grad->radial.size_x,
                (css_code_t)grad->radial.size_x_unit,
                (css_code_t)grad->radial.size_y,
                (css_code_t)grad->radial.size_y_unit,
                (css_code_t)grad->radial.pos_x_anchor,
                (css_code_t)grad->radial.pos_y_anchor);
        break;
    case CSS_GRADIENT_TYPE_CONIC:
        error = css__stylesheet_style_vappend(result, 8,
                (css_code_t)grad->conic.angle,
                (css_code_t)grad->conic.angle_unit,
                (css_code_t)grad->conic.pos_x,
                (css_code_t)grad->conic.pos_x_unit,
                (css_code_t)grad->conic.pos_y,
                (css_code_t)grad->conic.pos_y_unit,
                (css_code_t)grad->conic.pos_x_anchor,
                (css_code_t)grad->conic.pos_y_anchor);
        break;
    default:
        return CSS_INVALID;
    }
    if (error != CSS_OK) return error;

    uint32_t num_stops;
    css_gradient_stop *stops;
    switch (grad->type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        num_stops = grad->linear.num_stops;
        stops = grad->linear.stops; break;
    case CSS_GRADIENT_TYPE_RADIAL:
        num_stops = grad->radial.num_stops;
        stops = grad->radial.stops; break;
    case CSS_GRADIENT_TYPE_CONIC:
        num_stops = grad->conic.num_stops;
        stops = grad->conic.stops; break;
    default:
        num_stops = 0; stops = NULL; break;
    }
    error = css__stylesheet_style_append(result, (css_code_t)num_stops);
    if (error != CSS_OK) return error;

    for (uint32_t i = 0; i < num_stops; i++) {
        error = css__stylesheet_style_vappend(result, 10,
                (css_code_t)stops[i].color,
                (css_code_t)stops[i].position,
                (css_code_t)stops[i].unit,
                (css_code_t)(stops[i].has_position ? 1 : 0),
                (css_code_t)stops[i].second_position,
                (css_code_t)stops[i].second_unit,
                (css_code_t)(stops[i].has_second_position ? 1 : 0),
                (css_code_t)stops[i].hint,
                (css_code_t)stops[i].hint_unit,
                (css_code_t)(stops[i].has_hint ? 1 : 0));
        if (error != CSS_OK) return error;
    }

    return CSS_OK;
}

/* ================================================================== */
/* Parse background-image (WRAP implementation)                        */
/* ================================================================== */

css_error css__parse_background_image_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int op)
{
    (void)op;
    int orig_ctx = *ctx;
    css_error error;
    const css_token *token;
    bool match;

    consumeWhitespace(vector, ctx);

    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL) {
        *ctx = orig_ctx;
        return CSS_INVALID;
    }

    /* inherit */
    if (token->type == CSS_TOKEN_IDENT) {
        if (lwc_string_caseless_isequal(token->idata,
                    c->strings[INHERIT], &match) == lwc_error_ok && match) {
            parserutils_vector_iterate(vector, ctx);
            error = css_stylesheet_style_inherit(result,
                    CSS_PROP_BACKGROUND_IMAGE);
            if (error != CSS_OK) *ctx = orig_ctx;
            return error;
        }

        /* none */
        if (lwc_string_caseless_isequal(token->idata,
                    c->strings[NONE], &match) == lwc_error_ok && match) {
            parserutils_vector_iterate(vector, ctx);
            error = css__stylesheet_style_appendOPV(result,
                    CSS_PROP_BACKGROUND_IMAGE, 0, BACKGROUND_IMAGE_NONE);
            if (error != CSS_OK) *ctx = orig_ctx;
            return error;
        }
    }

    /* <uri> */
    if (token->type == CSS_TOKEN_URI) {
        lwc_string *uri = NULL;
        uint32_t uri_snumber;

        parserutils_vector_iterate(vector, ctx);

        error = c->sheet->resolve(c->sheet->resolve_pw,
                c->sheet->url, token->idata, &uri);
        if (error != CSS_OK) { *ctx = orig_ctx; return error; }

        error = css__stylesheet_string_add(c->sheet, uri, &uri_snumber);
        if (error != CSS_OK) { *ctx = orig_ctx; return error; }

        error = css__stylesheet_style_appendOPV(result,
                CSS_PROP_BACKGROUND_IMAGE, 0, BACKGROUND_IMAGE_URI);
        if (error != CSS_OK) { *ctx = orig_ctx; return error; }

        error = css__stylesheet_style_append(result, uri_snumber);
        if (error != CSS_OK) *ctx = orig_ctx;
        return error;
    }

    /* <gradient> */
    if (token->type == CSS_TOKEN_FUNCTION) {
        uint32_t layer_count = 0;

        /* Reserve space for opcode + count (2 words) */
        error = css__stylesheet_style_appendOPV(result,
                CSS_PROP_BACKGROUND_IMAGE, 0, BACKGROUND_IMAGE_NONE);
        if (error != CSS_OK) { *ctx = orig_ctx; return error; }
        uint32_t opcode_pos = result->used - 1;
        error = css__stylesheet_style_append(result, 0);
        if (error != CSS_OK) { *ctx = orig_ctx; return error; }
        uint32_t count_pos = result->used - 1;

        while (true) {
            css_gradient *grad = NULL;
            error = parse_gradient_for_style(c, token, vector, ctx,
                    &grad, result);
            if (error != CSS_OK) { *ctx = orig_ctx; return error; }

            error = append_gradient_layer(result, grad);
            css__gradient_destroy_wrapper(grad);
            if (error != CSS_OK) { *ctx = orig_ctx; return error; }

            layer_count++;

            /* Check for comma (another gradient layer follows) */
            consumeWhitespace(vector, ctx);
            token = parserutils_vector_peek(vector, *ctx);
            if (token != NULL && token->type == CSS_TOKEN_CHAR &&
                    tokenIsChar(token, ',')) {
                parserutils_vector_iterate(vector, ctx);
                consumeWhitespace(vector, ctx);
                token = parserutils_vector_peek(vector, *ctx);
                if (token == NULL || token->type != CSS_TOKEN_FUNCTION) {
                    *ctx = orig_ctx;
                    return CSS_INVALID;
                }
                continue;
            }
            break;
        }

        /* Write opcode + count into the reserved slots */
        result->bytecode[opcode_pos] = buildOPV(
                CSS_PROP_BACKGROUND_IMAGE, 0,
                BACKGROUND_IMAGE_GRADIENT);
        result->bytecode[count_pos] = (css_code_t)layer_count;

        return CSS_OK;
    }

    *ctx = orig_ctx;
    return CSS_INVALID;
}

/* ================================================================== */
/* Destroy helper                                                      */
/* ================================================================== */

void css__gradient_destroy_wrapper(css_gradient *grad)
{
    if (grad == NULL)
        return;

    css_gradient_stop *stops = NULL;

    switch (grad->type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        stops = grad->linear.stops;
        break;
    case CSS_GRADIENT_TYPE_RADIAL:
        stops = grad->radial.stops;
        break;
    case CSS_GRADIENT_TYPE_CONIC:
        stops = grad->conic.stops;
        break;
    default:
        break;
    }

    free(stops);
    free(grad);
}

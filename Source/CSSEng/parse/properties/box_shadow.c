/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2021 ~ 2024 Beijing FMSoft Technologies Co., Ltd.
 */

#include <assert.h>
#include <string.h>
#include <stdlib.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

#define MAX_SHADOW_LAYERS 10

typedef struct css__box_shadow_layer_tmp {
	uint8_t type;
	css_fixed offset_x;
	uint32_t offset_x_unit;
	css_fixed offset_y;
	uint32_t offset_y_unit;
	css_fixed blur;
	uint32_t blur_unit;
	css_fixed spread;
	uint32_t spread_unit;
	css_color color;
} css__box_shadow_layer_tmp;

static css_error css__parse_box_shadow_layer(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css__box_shadow_layer_tmp *out)
{
    css_fixed lengths[4] = { 0, 0, 0, 0 };
    uint32_t units[4] = { UNIT_PX, UNIT_PX, UNIT_PX, UNIT_PX };
    uint8_t count = 0;
    bool has_color = false;
    bool has_inset = false;
    uint16_t color_value = 0;
    uint32_t color_color = 0;

    if (out == NULL) {
        return CSS_BADPARM;
    }

    while (true) {
        const css_token *token;
        bool match = false;

        consumeWhitespace(vector, ctx);

        token = parserutils_vector_peek(vector, *ctx);
        if (token == NULL || tokenIsChar(token, ',') ||
                css__parse_is_important_boundary(token)) {
            break;
        }

        if (token->type == CSS_TOKEN_IDENT) {
            if (lwc_string_caseless_isequal(token->idata, c->strings[INSET],
                        &match) == lwc_error_ok && match) {
                if (has_inset) {
                    return CSS_INVALID;
                }
                has_inset = true;
                parserutils_vector_iterate(vector, ctx);
                continue;
            }
        }

        if (token->type == CSS_TOKEN_IDENT ||
                token->type == CSS_TOKEN_HASH ||
                token->type == CSS_TOKEN_FUNCTION) {
            int color_ctx = *ctx;
            css_error err = css__parse_colour_specifier(c, vector, &color_ctx,
                    &color_value, &color_color);
            if (err == CSS_OK) {
                if (has_color) {
                    return CSS_INVALID;
                }
                has_color = true;
                *ctx = color_ctx;
                continue;
            }
        }

        if (token->type == CSS_TOKEN_PERCENTAGE) {
            return CSS_INVALID;
        }

        if (token->type == CSS_TOKEN_NUMBER) {
            size_t consumed = 0;
            css_fixed num = css__number_from_lwc_string(token->idata, false,
                    &consumed);
            if (consumed != lwc_string_length(token->idata) || num != 0) {
                return CSS_INVALID;
            }

            if (count >= 4) {
                return CSS_INVALID;
            }

            lengths[count] = 0;
            units[count] = UNIT_PX;
            count++;
            parserutils_vector_iterate(vector, ctx);
            continue;
        }

        if (token->type == CSS_TOKEN_DIMENSION) {
            if (count >= 4) {
                return CSS_INVALID;
            }

            css_fixed len = 0;
            uint32_t unit = 0;
            int unit_ctx = *ctx;
            css_error err = css__parse_unit_specifier(c, vector, &unit_ctx,
                    UNIT_PX, &len, &unit, NULL);
            if (err != CSS_OK) {
                return err;
            }

            if (unit & UNIT_ANGLE || unit & UNIT_TIME || unit & UNIT_FREQ) {
                return CSS_INVALID;
            }

            lengths[count] = len;
            units[count] = unit;
            count++;
            *ctx = unit_ctx;
            continue;
        }

        return CSS_INVALID;
    }

    if (count < 2) {
        return CSS_INVALID;
    }

    out->type = CSS_BOX_SHADOW_OFFSET_X | CSS_BOX_SHADOW_OFFSET_Y;
    if (count > 2) {
        out->type |= CSS_BOX_SHADOW_BLUR;
    }
    if (count > 3) {
        out->type |= CSS_BOX_SHADOW_SPREAD;
    }
    if (has_color) {
        out->type |= CSS_BOX_SHADOW_COLOR;
    }
    if (has_inset) {
        out->type |= CSS_BOX_SHADOW_INSET;
    }

    out->offset_x = lengths[0];
    out->offset_x_unit = units[0];
    out->offset_y = lengths[1];
    out->offset_y_unit = units[1];
    out->blur = (count > 2) ? lengths[2] : 0;
    out->blur_unit = (count > 2) ? units[2] : UNIT_PX;
    out->spread = (count > 3) ? lengths[3] : 0;
    out->spread_unit = (count > 3) ? units[3] : UNIT_PX;
    out->color = has_color ? color_color : 0;

    return CSS_OK;
}

css_error css__parse_box_shadow_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int layer_count)
{
    (void)layer_count;
    int orig_ctx = *ctx;
    css_error error = CSS_INVALID;
    const css_token *token;
    bool match = false;

    consumeWhitespace(vector, ctx);

    token = parserutils_vector_peek(vector, *ctx);
    if (token == NULL) {
        *ctx = orig_ctx;
        return CSS_INVALID;
    }

    if (token->type == CSS_TOKEN_IDENT) {
        if (lwc_string_caseless_isequal(token->idata, c->strings[INHERIT],
                    &match) == lwc_error_ok && match) {
            parserutils_vector_iterate(vector, ctx);
            return css_stylesheet_style_inherit(result, CSS_PROP_BOX_SHADOW);
        }

        if (lwc_string_caseless_isequal(token->idata, c->strings[NONE],
                    &match) == lwc_error_ok && match) {
            parserutils_vector_iterate(vector, ctx);
            return css__stylesheet_style_appendOPV(result, CSS_PROP_BOX_SHADOW, 0,
                    BOX_SHADOW_NONE);
        }
    }

    css__box_shadow_layer_tmp layers[MAX_SHADOW_LAYERS];
    uint32_t layer_count_local = 0;

    while (true) {
        css__box_shadow_layer_tmp item;
        error = css__parse_box_shadow_layer(c, vector, ctx, &item);
        if (error != CSS_OK) {
            *ctx = orig_ctx;
            return error;
        }

        if (layer_count_local >= MAX_SHADOW_LAYERS) {
            *ctx = orig_ctx;
            return CSS_INVALID;
        }

        layers[layer_count_local++] = item;

        consumeWhitespace(vector, ctx);
        token = parserutils_vector_peek(vector, *ctx);
        if (token != NULL && tokenIsChar(token, ',')) {
            parserutils_vector_iterate(vector, ctx);
            continue;
        }
        break;
    }

    error = css__stylesheet_style_appendOPV(result, CSS_PROP_BOX_SHADOW, 0,
            BOX_SHADOW_SET | BOX_SHADOW_LIST);
    if (error != CSS_OK) {
        *ctx = orig_ctx;
        return error;
    }

    error = css__stylesheet_style_append(result, (css_code_t) layer_count_local);
    if (error != CSS_OK) {
        *ctx = orig_ctx;
        return error;
    }

    for (uint32_t i = 0; i < layer_count_local; i++) {
        const css__box_shadow_layer_tmp *it = &layers[i];
        error = css__stylesheet_style_append(result, (css_code_t) it->type);
        if (error != CSS_OK) {
            *ctx = orig_ctx;
            return error;
        }

        error = css__stylesheet_style_vappend(result, 8,
                it->offset_x, (css_code_t) it->offset_x_unit,
                it->offset_y, (css_code_t) it->offset_y_unit,
                it->blur, (css_code_t) it->blur_unit,
                it->spread, (css_code_t) it->spread_unit);
        if (error != CSS_OK) {
            *ctx = orig_ctx;
            return error;
        }

        error = css__stylesheet_style_append(result, (css_code_t) it->color);
        if (error != CSS_OK) {
            *ctx = orig_ctx;
            return error;
        }
    }

    return CSS_OK;
}

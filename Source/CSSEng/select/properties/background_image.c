/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 * Copyright (C) 2021-2023 Beijing FMSoft Technologies Co., Ltd.
 */

#include <string.h>
#include <stdlib.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/language.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"

#include "parse/properties/properties.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"

/* ------------------------------------------------------------------ */
/* Helpers for gradient cascade & compose                             */
/* ------------------------------------------------------------------ */

/* Free any old gradients stored in the computed style for background-image. */
void css__computed_background_gradients_destroy(css_computed_style *style)
{
    css_computed_gradient_list *list = style->background_gradients;
    if (list == NULL)
        return;
    for (uint32_t i = 0; i < list->count; i++) {
        css_gradient *grad = &list->gradients[i];
        switch (grad->type) {
        case CSS_GRADIENT_TYPE_LINEAR: free(grad->linear.stops); break;
        case CSS_GRADIENT_TYPE_RADIAL: free(grad->radial.stops); break;
        case CSS_GRADIENT_TYPE_CONIC: free(grad->conic.stops); break;
        default: break;
        }
    }
    free(list);
    style->background_gradients = NULL;
}

/* Decode one gradient layer from bytecode into a css_gradient struct.
   On entry, style->bytecode points to the type_word of the next layer.
   On success, the bytecode pointer is advanced past all the layer's data
   and *grad_out receives the allocated gradient (caller owns). */
static css_error cascade_decode_gradient_layer(css_style *style,
        css_gradient *grad)
{
    memset(grad, 0, sizeof(*grad));

    uint32_t type_word = *style->bytecode;
    advance_bytecode(style, sizeof(css_code_t));

    grad->type = (css_gradient_type)(type_word & 0xFF);
    bool repeating = (type_word & 0x100) != 0;

    /* Decode gradient-type-specific parameters */
    switch (grad->type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        grad->linear.repeating = repeating;
        grad->linear.angle = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->linear.angle_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        break;

    case CSS_GRADIENT_TYPE_RADIAL:
        grad->radial.repeating = repeating;
        grad->radial.shape = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.size = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.pos_x = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.pos_x_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.pos_y = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.pos_y_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.size_x = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.size_x_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.size_y = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.size_y_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.pos_x_anchor = (uint8_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->radial.pos_y_anchor = (uint8_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        break;

    case CSS_GRADIENT_TYPE_CONIC:
        grad->conic.repeating = repeating;
        grad->conic.angle = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.angle_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.pos_x = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.pos_x_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.pos_y = (int32_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.pos_y_unit = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.pos_x_anchor = (uint8_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        grad->conic.pos_y_anchor = (uint8_t)*style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));
        break;

    default:
        return CSS_INVALID;
    }

    /* Decode color stops */
    uint32_t num_stops = *style->bytecode;
    advance_bytecode(style, sizeof(css_code_t));

    css_gradient_stop *stops = NULL;
    if (num_stops > 0) {
        stops = calloc(num_stops, sizeof(css_gradient_stop));
        if (stops == NULL) {
            return CSS_NOMEM;
        }

        for (uint32_t i = 0; i < num_stops; i++) {
            stops[i].color = (css_color)*style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].position = (int32_t)*style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].unit = *style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].has_position = (*style->bytecode != 0);
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].second_position = (css_fixed)*style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].second_unit = *style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].has_second_position = (*style->bytecode != 0);
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].hint = (css_fixed)*style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].hint_unit = *style->bytecode;
            advance_bytecode(style, sizeof(css_code_t));
            stops[i].has_hint = (*style->bytecode != 0);
            advance_bytecode(style, sizeof(css_code_t));
        }
    }

    /* Attach stops to the correct union member */
    switch (grad->type) {
    case CSS_GRADIENT_TYPE_LINEAR:
        grad->linear.stops = stops;
        grad->linear.num_stops = num_stops;
        break;
    case CSS_GRADIENT_TYPE_RADIAL:
        grad->radial.stops = stops;
        grad->radial.num_stops = num_stops;
        break;
    case CSS_GRADIENT_TYPE_CONIC:
        grad->conic.stops = stops;
        grad->conic.num_stops = num_stops;
        break;
    default:
        free(stops);
        return CSS_INVALID;
    }

    return CSS_OK;
}

/* ------------------------------------------------------------------ */
/* Cascade                                                             */
/* ------------------------------------------------------------------ */

css_error css__cascade_background_image(uint32_t opv, css_style *style,
        css_select_state *state)
{
    uint16_t value = getValue(opv);

    /* Gradient path: multi-layer gradient bytecode */
    if (value == BACKGROUND_IMAGE_GRADIENT) {
        uint32_t layer_count = *style->bytecode;
        advance_bytecode(style, sizeof(css_code_t));

        /* Skip if doesn't outrank existing */
        if (!css__outranks_existing(getOpcode(opv), isImportant(opv),
                    state, isInherit(opv))) {
            /* Skip past all layer data without decoding */
            for (uint32_t i = 0; i < layer_count; i++) {
                uint32_t tw = *style->bytecode;
                advance_bytecode(style, sizeof(css_code_t));
                css_gradient_type gt = (css_gradient_type)(tw & 0xFF);
                uint32_t param_words;
                switch (gt) {
                case CSS_GRADIENT_TYPE_LINEAR:  param_words = 2; break;
                case CSS_GRADIENT_TYPE_RADIAL:  param_words = 12; break;
                case CSS_GRADIENT_TYPE_CONIC:   param_words = 8; break;
                default: return CSS_INVALID;
                }
                /* Skip param words */
                style->used -= param_words;
                style->bytecode += param_words;

                uint32_t ns = *style->bytecode;
                advance_bytecode(style, sizeof(css_code_t));
                /* Skip stop data (10 words per stop). */
                style->used -= ns * 10;
                style->bytecode += ns * 10;
            }
            return CSS_OK;
        }

        /* Free old gradients and allocate new array */
        css__computed_background_gradients_destroy(state->computed);

        css_computed_gradient_list *gradients = calloc(1,
                sizeof(*gradients) + layer_count * sizeof(css_gradient));
        if (gradients == NULL) {
            return CSS_NOMEM;
        }
        gradients->count = layer_count;

        for (uint32_t i = 0; i < layer_count; i++) {
            css_error err = cascade_decode_gradient_layer(style,
                    &gradients->gradients[i]);
            if (err != CSS_OK) {
                for (uint32_t j = 0; j < i; j++) {
                    css_gradient *g = &gradients->gradients[j];
                    if (g->type == CSS_GRADIENT_TYPE_LINEAR) free(g->linear.stops);
                    else if (g->type == CSS_GRADIENT_TYPE_RADIAL) free(g->radial.stops);
                    else if (g->type == CSS_GRADIENT_TYPE_CONIC) free(g->conic.stops);
                }
                free(gradients);
                return err;
            }
        }

        /* Transfer calc() indices from sheet-global to computed-local.
         * Gradient stop positions that contain calc() expressions are
         * stored with unit=CSS_UNIT_CALC and position=sheet-calc-index.
         * After transfer, position holds the computed-local index. */
        for (uint32_t i = 0; i < layer_count; i++) {
            css_gradient *grad = &gradients->gradients[i];
            css_gradient_stop *stops_arr = NULL;
            uint32_t num_stops = 0;

            switch (grad->type) {
            case CSS_GRADIENT_TYPE_LINEAR:
                stops_arr = grad->linear.stops;
                num_stops = grad->linear.num_stops;
                break;
            case CSS_GRADIENT_TYPE_RADIAL:
                stops_arr = grad->radial.stops;
                num_stops = grad->radial.num_stops;
                break;
            case CSS_GRADIENT_TYPE_CONIC:
                stops_arr = grad->conic.stops;
                num_stops = grad->conic.num_stops;
                break;
            default:
                break;
            }

            for (uint32_t j = 0; j < num_stops; j++) {
                if (stops_arr[j].unit == CSS_UNIT_CALC) {
                    uint32_t new_idx = css__cascade_transfer_calc(
                            style, state, getOpcode(opv),
                            (css_fixed)stops_arr[j].position);
                    if (new_idx == UINT32_MAX) {
                        /* Transfer failed; downgrade to no position */
                        stops_arr[j].has_position = false;
                        stops_arr[j].position = 0;
                        stops_arr[j].unit = CSS_UNIT_PCT;
                    } else {
                        stops_arr[j].position = (int32_t)new_idx;
                    }
                }
                if (stops_arr[j].has_second_position &&
                        stops_arr[j].second_unit == CSS_UNIT_CALC) {
                    uint32_t new_idx = css__cascade_transfer_calc(style,
                            state, getOpcode(opv),
                            stops_arr[j].second_position);
                    if (new_idx == UINT32_MAX)
                        stops_arr[j].has_second_position = false;
                    else
                        stops_arr[j].second_position = (css_fixed)new_idx;
                }
                if (stops_arr[j].has_hint &&
                        stops_arr[j].hint_unit == CSS_UNIT_CALC) {
                    uint32_t new_idx = css__cascade_transfer_calc(style,
                            state, getOpcode(opv), stops_arr[j].hint);
                    if (new_idx == UINT32_MAX)
                        stops_arr[j].has_hint = false;
                    else
                        stops_arr[j].hint = (css_fixed)new_idx;
                }
            }

#define TRANSFER_GRADIENT_CALC(value_, unit_) do {                    \
            if ((unit_) == CSS_UNIT_CALC) {                           \
                uint32_t idx_ = css__cascade_transfer_calc(style,     \
                        state, getOpcode(opv), (value_));              \
                if (idx_ == UINT32_MAX) {                             \
                    (value_) = 0; (unit_) = CSS_UNIT_PX;              \
                } else {                                              \
                    (value_) = (css_fixed)idx_;                       \
                }                                                     \
            }                                                         \
        } while (0)
            if (grad->type == CSS_GRADIENT_TYPE_RADIAL) {
                TRANSFER_GRADIENT_CALC(grad->radial.pos_x,
                        grad->radial.pos_x_unit);
                TRANSFER_GRADIENT_CALC(grad->radial.pos_y,
                        grad->radial.pos_y_unit);
                TRANSFER_GRADIENT_CALC(grad->radial.size_x,
                        grad->radial.size_x_unit);
                TRANSFER_GRADIENT_CALC(grad->radial.size_y,
                        grad->radial.size_y_unit);
            } else if (grad->type == CSS_GRADIENT_TYPE_CONIC) {
                TRANSFER_GRADIENT_CALC(grad->conic.pos_x,
                        grad->conic.pos_x_unit);
                TRANSFER_GRADIENT_CALC(grad->conic.pos_y,
                        grad->conic.pos_y_unit);
            }
#undef TRANSFER_GRADIENT_CALC
        }

        state->computed->background_gradients = gradients;

        /* Mark background_image as "image" (not none, not inherit) */
        return set_background_image(state->computed,
                CSS_BACKGROUND_IMAGE_IMAGE, NULL);
    }

    /* For URI/NONE/INHERIT: free any old gradients */
    if (css__outranks_existing(getOpcode(opv), isImportant(opv),
                state, isInherit(opv))) {
        css__computed_background_gradients_destroy(state->computed);
    }

    /* Fall back to existing URI/NONE handling */
    return css__cascade_uri_none(opv, style, state, set_background_image);
}

css_error css__set_background_image_from_hint(const css_hint *hint,
        css_computed_style *style)
{
    css_error error;

    error = set_background_image(style, hint->status, hint->data.string);

    if (hint->data.string != NULL)
        lwc_string_unref(hint->data.string);

    return error;
}

css_error css__initial_background_image(css_select_state *state)
{
    css__computed_background_gradients_destroy(state->computed);

    return set_background_image(state->computed,
            CSS_BACKGROUND_IMAGE_NONE, NULL);
}

/* ------------------------------------------------------------------ */
/* Compose                                                            */
/* ------------------------------------------------------------------ */

static css_error compose_copy_gradient_calc(const css_computed_style *src,
        css_computed_style *result, css_fixed *value, uint32_t *unit)
{
    if (*unit != CSS_UNIT_CALC)
        return CSS_OK;
    uint32_t old = (uint32_t)*value;
    if (old >= src->calc_expression_count ||
            src->calc_expressions[old] == NULL) {
        *value = 0;
        *unit = CSS_UNIT_PX;
        return CSS_OK;
    }
    uint32_t slot;
    css_error error = css__copy_computed_calc(src, result, old, &slot);
    if (error != CSS_OK)
        return error;
    *value = (css_fixed)slot;
    return CSS_OK;
}

static css_error compose_remap_gradient_calc(const css_computed_style *src,
        css_computed_style *result, css_gradient *g,
        css_gradient_stop *stops, uint32_t num_stops)
{
    css_error error = CSS_OK;
#define COPY_GRADIENT_CALC(v, u) do { \
    error = compose_copy_gradient_calc(src, result, &(v), &(u)); \
    if (error != CSS_OK) return error; \
} while (0)
    if (g->type == CSS_GRADIENT_TYPE_LINEAR) {
        COPY_GRADIENT_CALC(g->linear.angle, g->linear.angle_unit);
    } else if (g->type == CSS_GRADIENT_TYPE_RADIAL) {
        COPY_GRADIENT_CALC(g->radial.pos_x, g->radial.pos_x_unit);
        COPY_GRADIENT_CALC(g->radial.pos_y, g->radial.pos_y_unit);
        COPY_GRADIENT_CALC(g->radial.size_x, g->radial.size_x_unit);
        COPY_GRADIENT_CALC(g->radial.size_y, g->radial.size_y_unit);
    } else if (g->type == CSS_GRADIENT_TYPE_CONIC) {
        COPY_GRADIENT_CALC(g->conic.angle, g->conic.angle_unit);
        COPY_GRADIENT_CALC(g->conic.pos_x, g->conic.pos_x_unit);
        COPY_GRADIENT_CALC(g->conic.pos_y, g->conic.pos_y_unit);
    }
    for (uint32_t i = 0; i < num_stops; i++) {
        COPY_GRADIENT_CALC(stops[i].position, stops[i].unit);
        COPY_GRADIENT_CALC(stops[i].second_position, stops[i].second_unit);
        COPY_GRADIENT_CALC(stops[i].hint, stops[i].hint_unit);
    }
#undef COPY_GRADIENT_CALC
    return CSS_OK;
}

/* Deep-copy gradient array from src to result. */
static css_error compose_copy_gradients(const css_computed_style *src,
        css_computed_style *result)
{
    /* Free any existing gradients in result */
    css__computed_background_gradients_destroy(result);

    if (src == NULL || src->background_gradients == NULL) {
        return CSS_OK;
    }

    uint32_t count = src->background_gradients->count;
    css_computed_gradient_list *copy = calloc(1,
            sizeof(*copy) + count * sizeof(css_gradient));
    if (copy == NULL) {
        return CSS_NOMEM;
    }
    copy->count = count;

    for (uint32_t i = 0; i < count; i++) {
        const css_gradient *src_grad = &src->background_gradients->gradients[i];
        css_gradient *g = &copy->gradients[i];

        g->type = src_grad->type;

        /* Deep-copy type-specific data */
        css_gradient_stop *stops = NULL;
        uint32_t num_stops = 0;

        switch (src_grad->type) {
        case CSS_GRADIENT_TYPE_LINEAR:
            g->linear = src_grad->linear;
            num_stops = src_grad->linear.num_stops;
            stops = src_grad->linear.stops;
            break;
        case CSS_GRADIENT_TYPE_RADIAL:
            g->radial = src_grad->radial;
            num_stops = src_grad->radial.num_stops;
            stops = src_grad->radial.stops;
            break;
        case CSS_GRADIENT_TYPE_CONIC:
            g->conic = src_grad->conic;
            num_stops = src_grad->conic.num_stops;
            stops = src_grad->conic.stops;
            break;
        default:
            break;
        }

        /* Deep-copy stops array */
        if (num_stops > 0 && stops != NULL) {
            css_gradient_stop *stops_copy = calloc(num_stops,
                    sizeof(css_gradient_stop));
            if (stops_copy == NULL) {
                for (uint32_t j = 0; j < i; j++) {
                    css_gradient *old = &copy->gradients[j];
                    if (old->type == CSS_GRADIENT_TYPE_LINEAR) free(old->linear.stops);
                    else if (old->type == CSS_GRADIENT_TYPE_RADIAL) free(old->radial.stops);
                    else if (old->type == CSS_GRADIENT_TYPE_CONIC) free(old->conic.stops);
                }
                free(copy);
                return CSS_NOMEM;
            }
            memcpy(stops_copy, stops, num_stops * sizeof(css_gradient_stop));

            switch (g->type) {
            case CSS_GRADIENT_TYPE_LINEAR:
                g->linear.stops = stops_copy; break;
            case CSS_GRADIENT_TYPE_RADIAL:
                g->radial.stops = stops_copy; break;
            case CSS_GRADIENT_TYPE_CONIC:
                g->conic.stops = stops_copy; break;
            default: break;
            }
            css_error error = compose_remap_gradient_calc(src, result, g,
                    stops_copy, num_stops);
            if (error != CSS_OK) {
                for (uint32_t j = 0; j <= i; j++) {
                    css_gradient *old = &copy->gradients[j];
                    if (old->type == CSS_GRADIENT_TYPE_LINEAR) free(old->linear.stops);
                    else if (old->type == CSS_GRADIENT_TYPE_RADIAL) free(old->radial.stops);
                    else if (old->type == CSS_GRADIENT_TYPE_CONIC) free(old->conic.stops);
                }
                free(copy);
                return error;
            }
        } else {
            /* Ensure stops pointer is NULL when count is 0 */
            switch (g->type) {
            case CSS_GRADIENT_TYPE_LINEAR:
                g->linear.stops = NULL; g->linear.num_stops = 0; break;
            case CSS_GRADIENT_TYPE_RADIAL:
                g->radial.stops = NULL; g->radial.num_stops = 0; break;
            case CSS_GRADIENT_TYPE_CONIC:
                g->conic.stops = NULL; g->conic.num_stops = 0; break;
            default: break;
            }
        }
    }

    result->background_gradients = copy;
    return CSS_OK;
}

css_error css__compose_background_image(const css_computed_style *parent,
        const css_computed_style *child,
        css_computed_style *result)
{
    lwc_string *url;
    uint8_t type = get_background_image(child, &url);

    if (type == CSS_BACKGROUND_IMAGE_INHERIT) {
        type = get_background_image(parent, &url);

        /* Also inherit gradients from parent */
        css_error err = compose_copy_gradients(parent, result);
        if (err != CSS_OK) return err;
    } else {
        /* Copy gradients from child */
        css_error err = compose_copy_gradients(child, result);
        if (err != CSS_OK) return err;
    }

    return set_background_image(result, type, url);
}

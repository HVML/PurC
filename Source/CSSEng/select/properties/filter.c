/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *          http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2021 ~ 2026 Beijing FMSoft Technologies Co., Ltd.
 */

#include <stdlib.h>
#include <string.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/language.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"

static css_error filter_validate_bytecode(const css_style *style,
        uint32_t *count_out)
{
    css_style probe = *style;
    if (probe.used < 1)
        return CSS_INVALID;
    uint32_t count = *((uint32_t *)probe.bytecode);
    advance_bytecode(&probe, sizeof(uint32_t));
    if (count > CSS_FILTER_MAX_FUNCTIONS)
        return CSS_INVALID;
    for (uint32_t i = 0; i < count; i++) {
        if (probe.used < 1)
            return CSS_INVALID;
        uint32_t type = *((uint32_t *)probe.bytecode);
        advance_bytecode(&probe, sizeof(uint32_t));
        if (type > CSS_FILTER_FUNCTION_URL)
            return CSS_INVALID;
        uint32_t words = type == CSS_FILTER_FUNCTION_URL ? 1 :
                type == CSS_FILTER_FUNCTION_DROP_SHADOW ? 8 : 2;
        if (probe.used < words)
            return CSS_INVALID;
        advance_bytecode(&probe, words * sizeof(css_code_t));
    }
    *count_out = count;
    return CSS_OK;
}

static void filter_destroy_calc_value(css_computed_style *style,
        const css_filter_value *value)
{
    if (value->unit == CSS_UNIT_CALC && value->value >= 0 &&
            (uint32_t)value->value < style->calc_expression_count) {
        uint32_t index = (uint32_t)value->value;
        if (style->calc_expressions[index] != NULL) {
            css__calc_destroy(style->calc_expressions[index]);
            style->calc_expressions[index] = NULL;
        }
    }
}

static void filter_list_destroy(css_computed_style *style,
        css_computed_filter_list *list)
{
    if (list == NULL)
        return;
    for (uint32_t i = 0; i < list->count; i++) {
        css_filter_function *item = &list->items[i];
        if (item->type == CSS_FILTER_FUNCTION_URL) {
            if (item->data.url != NULL)
                lwc_string_unref(item->data.url);
        } else if (item->type == CSS_FILTER_FUNCTION_DROP_SHADOW) {
            filter_destroy_calc_value(style,
                    &item->data.drop_shadow.offset_x);
            filter_destroy_calc_value(style,
                    &item->data.drop_shadow.offset_y);
            filter_destroy_calc_value(style,
                    &item->data.drop_shadow.blur_radius);
        } else {
            filter_destroy_calc_value(style, &item->data.value);
        }
    }
    free(list);
}

void css__computed_filter_properties_destroy(css_computed_style *style)
{
    if (style == NULL || style->filter_properties == NULL)
        return;
    filter_list_destroy(style, style->filter_properties);
    style->filter_properties = NULL;
}

static void filter_clear_list(css_computed_style *style)
{
    if (style->filter_properties != NULL) {
        filter_list_destroy(style, style->filter_properties);
        style->filter_properties = NULL;
    }
}

static css_error filter_copy_calc(const css_computed_style *source,
        css_computed_style *destination, css_filter_value *value)
{
    if (value->unit != CSS_UNIT_CALC)
        return CSS_OK;
    uint32_t old = (uint32_t)value->value;
    if (old >= source->calc_expression_count ||
            source->calc_expressions[old] == NULL) {
        value->value = 0;
        value->unit = CSS_UNIT_PX;
        return CSS_OK;
    }
    uint32_t slot;
    css_error error = css__copy_computed_calc(source, destination, old,
            &slot);
    if (error != CSS_OK) {
        value->value = 0;
        value->unit = CSS_UNIT_PX;
        return error;
    }
    value->value = (css_fixed)slot;
    return CSS_OK;
}

static css_error filter_list_clone(const css_computed_style *source_style,
        const css_computed_filter_list *source,
        css_computed_style *destination_style,
        css_computed_filter_list **result)
{
    *result = NULL;
    if (source == NULL)
        return CSS_OK;
    size_t size = sizeof(*source) + source->count * sizeof(source->items[0]);
    css_computed_filter_list *copy = calloc(1, size);
    if (copy == NULL)
        return CSS_NOMEM;
    copy->count = source->count;
    for (uint32_t i = 0; i < source->count; i++) {
        const css_filter_function *source_item = &source->items[i];
        css_filter_function *item = &copy->items[i];
        item->type = source_item->type;
        css_error error = CSS_OK;
        if (item->type == CSS_FILTER_FUNCTION_URL) {
            if (source_item->data.url != NULL)
                item->data.url = lwc_string_ref(source_item->data.url);
        } else if (item->type == CSS_FILTER_FUNCTION_DROP_SHADOW) {
            item->data.drop_shadow.offset_x =
                    source_item->data.drop_shadow.offset_x;
            error = filter_copy_calc(source_style, destination_style,
                    &item->data.drop_shadow.offset_x);
            if (error == CSS_OK) {
                item->data.drop_shadow.offset_y =
                        source_item->data.drop_shadow.offset_y;
                error = filter_copy_calc(source_style, destination_style,
                        &item->data.drop_shadow.offset_y);
            }
            if (error == CSS_OK) {
                item->data.drop_shadow.blur_radius =
                        source_item->data.drop_shadow.blur_radius;
                error = filter_copy_calc(source_style, destination_style,
                        &item->data.drop_shadow.blur_radius);
            }
            item->data.drop_shadow.color =
                    source_item->data.drop_shadow.color;
            item->data.drop_shadow.color_is_current_color =
                    source_item->data.drop_shadow.color_is_current_color;
        } else {
            item->data.value = source_item->data.value;
            error = filter_copy_calc(source_style, destination_style,
                    &item->data.value);
        }
        if (error != CSS_OK) {
            copy->count = i + 1;
            filter_list_destroy(destination_style, copy);
            return error;
        }
    }
    *result = copy;
    return CSS_OK;
}

css_error css__cascade_filter(uint32_t opv, css_style *style,
        css_select_state *state)
{
    uint8_t type = CSS_FILTER_INHERIT;
    css_computed_filter_list *list = NULL;
    bool outranks = css__outranks_existing(getOpcode(opv), isImportant(opv),
            state, isInherit(opv));

    uint32_t count = 0;
    if (!isInherit(opv) && getValue(opv) == FILTER_LIST) {
        css_error error = filter_validate_bytecode(style, &count);
        if (error != CSS_OK)
            return error;
    }

    if (!outranks) {
        if (!isInherit(opv) && getValue(opv) == FILTER_LIST) {
            advance_bytecode(style, sizeof(uint32_t));
            for (uint32_t i = 0; i < count; i++) {
                uint32_t item_type = *((uint32_t *)style->bytecode);
                advance_bytecode(style, sizeof(uint32_t));
                uint32_t payload_words = item_type == CSS_FILTER_FUNCTION_URL ?
                        1 : item_type == CSS_FILTER_FUNCTION_DROP_SHADOW ? 8 : 2;
                advance_bytecode(style, payload_words * sizeof(uint32_t));
            }
        }
        return CSS_OK;
    }

    if (!isInherit(opv)) {
        type = CSS_FILTER_SET;
        if (getValue(opv) == FILTER_LIST) {
            advance_bytecode(style, sizeof(uint32_t));
            list = calloc(1, sizeof(*list) + count * sizeof(list->items[0]));
            if (list == NULL)
                return CSS_NOMEM;
            list->count = count;
            for (uint32_t i = 0; i < count; i++) {
                css_filter_function *item = &list->items[i];
                item->type = *((uint32_t *)style->bytecode);
                advance_bytecode(style, sizeof(uint32_t));
                if (item->type == CSS_FILTER_FUNCTION_URL) {
                    lwc_string *url = NULL;
                    css_error error = css__stylesheet_string_get(style->sheet,
                            *((uint32_t *)style->bytecode), &url);
                    advance_bytecode(style, sizeof(uint32_t));
                    if (error != CSS_OK) {
                        filter_list_destroy(state->computed, list);
                        return error;
                    }
                    item->data.url = lwc_string_ref(url);
                } else if (item->type == CSS_FILTER_FUNCTION_DROP_SHADOW) {
                    css_filter_value *values[] = {
                        &item->data.drop_shadow.offset_x,
                        &item->data.drop_shadow.offset_y,
                        &item->data.drop_shadow.blur_radius
                    };
                    for (uint32_t j = 0; j < 3; j++) {
                        css_fixed value = *((css_fixed *)style->bytecode);
                        advance_bytecode(style, sizeof(css_fixed));
                        uint32_t unit = *((uint32_t *)style->bytecode);
                        advance_bytecode(style, sizeof(uint32_t));
                        css_unit computed_unit = css__to_css_unit(unit);
                        if (unit == UNIT_CALC) {
                            uint32_t slot = css__cascade_transfer_calc(style,
                                    state, opv, value);
                            if (slot == UINT32_MAX) {
                                filter_list_destroy(state->computed, list);
                                return CSS_NOMEM;
                            }
                            value = (css_fixed)slot;
                        }
                        values[j]->unit = computed_unit;
                        values[j]->value = value;
                    }
                    item->data.drop_shadow.color =
                            *((css_color *)style->bytecode);
                    advance_bytecode(style, sizeof(css_color));
                    item->data.drop_shadow.color_is_current_color =
                            *((uint32_t *)style->bytecode) != 0;
                    advance_bytecode(style, sizeof(uint32_t));
                } else {
                    css_fixed value = *((css_fixed *)style->bytecode);
                    advance_bytecode(style, sizeof(css_fixed));
                    uint32_t unit = *((uint32_t *)style->bytecode);
                    advance_bytecode(style, sizeof(uint32_t));
                    css_unit computed_unit = css__to_css_unit(unit);
                    if (unit == UNIT_CALC) {
                        uint32_t slot = css__cascade_transfer_calc(style, state,
                                opv, value);
                        if (slot == UINT32_MAX) {
                            filter_list_destroy(state->computed, list);
                            return CSS_NOMEM;
                        }
                        value = (css_fixed)slot;
                    }
                    item->data.value.unit = computed_unit;
                    item->data.value.value = value;
                }
            }
        }
    }

    filter_clear_list(state->computed);
    css_error error = set_filter(state->computed, type, list);
    if (error != CSS_OK)
        filter_list_destroy(state->computed, list);
    return error;
}

css_error css__set_filter_from_hint(const css_hint *hint,
        css_computed_style *style)
{
    css_computed_filter_list *list = NULL;
    if (hint->status == CSS_FILTER_SET && hint->data.string != NULL) {
        list = calloc(1, sizeof(*list) + sizeof(list->items[0]));
        if (list == NULL) {
            lwc_string_unref(hint->data.string);
            return CSS_NOMEM;
        }
        list->count = 1;
        list->items[0].type = CSS_FILTER_FUNCTION_URL;
        list->items[0].data.url = hint->data.string;
    } else if (hint->data.string != NULL) {
        lwc_string_unref(hint->data.string);
    }
    filter_clear_list(style);
    css_error error = set_filter(style, hint->status, list);
    if (error != CSS_OK)
        filter_list_destroy(style, list);
    return error;
}

css_error css__initial_filter(css_select_state *state)
{
    filter_clear_list(state->computed);
    return set_filter(state->computed, CSS_FILTER_SET, NULL);
}

css_error css__compose_filter(const css_computed_style *parent,
        const css_computed_style *child, css_computed_style *result)
{
    const css_computed_filter_list *list;
    const css_computed_style *source = child;
    uint8_t type = get_filter(child, &list);
    if (type == CSS_FILTER_INHERIT) {
        source = parent;
        type = get_filter(parent, &list);
    }
    css_computed_filter_list *copy = NULL;
    css_error error = filter_list_clone(source, list, result, &copy);
    if (error != CSS_OK)
        return error;
    filter_clear_list(result);
    error = set_filter(result, type, copy);
    if (error != CSS_OK)
        filter_list_destroy(result, copy);
    return error;
}

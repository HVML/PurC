///////////////////////////////////////////////////////////////////////////////
//                          IMPORTANT NOTICE
//
// The following open source license statement does not apply to any
// entity in the Exception List published by FMSoft.
//
// For more information, please visit:
//
// https://www.fmsoft.cn/exception-list
//
///////////////////////////////////////////////////////////////////////////////
/**
 \verbatim

    This file is part of HybridOS, a developing operating system based on
    MiniGUI. HybridOs will support embedded systems and smart IoT devices.

    Copyright (C) 2020 Beijing FMSoft Technologies Co., Ltd.

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Lesser General License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Lesser General License for more details.

    You should have received a copy of the GNU Lesser General License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

    Or,

    As this program is a library, any link to this program must follow
    GNU Lesser General License version 3 (LGPLv3). If you cannot accept
    LGPLv3, you need to be licensed from FMSoft.

    If you have got a commercial license of this program, please use it
    under the terms and conditions of the commercial license.

    For more information about the commercial license, please refer to
    <http://www.minigui.com/blog/minigui-licensing-policy/>.

 \endverbatim
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"
#include <string.h>

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error css__cascade_box_shadow(uint32_t opv, css_style *style,
        css_select_state *state)
{
    uint16_t value = getValue(opv);
    uint8_t v = CSS_BOX_SHADOW_INHERIT;
    css_computed_box_shadow_item *items = NULL;
    uint32_t count = 0;

    if (isInherit(opv)) {
        /* v already CSS_BOX_SHADOW_INHERIT */
    } else if (value == BOX_SHADOW_NONE) {
        v = CSS_BOX_SHADOW_NONE;
    } else {
        if (value & BOX_SHADOW_LIST) {
            count = *((uint32_t *) style->bytecode);
            advance_bytecode(style, sizeof(uint32_t));

            if (count > 0) {
                items = calloc(count, sizeof(*items));
                if (items == NULL) {
                    return CSS_NOMEM;
                }

                for (uint32_t i = 0; i < count; i++) {
                    uint32_t t = *((uint32_t *) style->bytecode);
                    advance_bytecode(style, sizeof(uint32_t));

                    items[i].type = (uint8_t) t;

                    items[i].offset_x = *((css_fixed *) style->bytecode);
                    advance_bytecode(style, sizeof(css_fixed));
                    items[i].offset_x_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
                    advance_bytecode(style, sizeof(uint32_t));

                    items[i].offset_y = *((css_fixed *) style->bytecode);
                    advance_bytecode(style, sizeof(css_fixed));
                    items[i].offset_y_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
                    advance_bytecode(style, sizeof(uint32_t));

                    items[i].blur = *((css_fixed *) style->bytecode);
                    advance_bytecode(style, sizeof(css_fixed));
                    items[i].blur_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
                    advance_bytecode(style, sizeof(uint32_t));

                    items[i].spread = *((css_fixed *) style->bytecode);
                    advance_bytecode(style, sizeof(css_fixed));
                    items[i].spread_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
                    advance_bytecode(style, sizeof(uint32_t));

                    items[i].color = *((css_color *) style->bytecode);
                    advance_bytecode(style, sizeof(css_color));
                }

                v = items[0].type;
            } else {
                v = CSS_BOX_SHADOW_NONE;
            }
        } else {
            items = calloc(1, sizeof(*items));
            if (items == NULL) {
                return CSS_NOMEM;
            }
            count = 1;

            items[0].type = CSS_BOX_SHADOW_OFFSET_X | CSS_BOX_SHADOW_OFFSET_Y;

            items[0].offset_x = *((css_fixed *) style->bytecode);
            advance_bytecode(style, sizeof(css_fixed));
            items[0].offset_x_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
            advance_bytecode(style, sizeof(uint32_t));

            items[0].offset_y = *((css_fixed *) style->bytecode);
            advance_bytecode(style, sizeof(css_fixed));
            items[0].offset_y_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
            advance_bytecode(style, sizeof(uint32_t));

            if (value & BOX_SHADOW_BLUR) {
                items[0].type |= CSS_BOX_SHADOW_BLUR;
                items[0].blur = *((css_fixed *) style->bytecode);
                advance_bytecode(style, sizeof(css_fixed));
                items[0].blur_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
                advance_bytecode(style, sizeof(uint32_t));
            }

            if (value & BOX_SHADOW_SPREAD) {
                items[0].type |= CSS_BOX_SHADOW_SPREAD;
                items[0].spread = *((css_fixed *) style->bytecode);
                advance_bytecode(style, sizeof(css_fixed));
                items[0].spread_unit = css__to_css_unit(*((uint32_t *) style->bytecode));
                advance_bytecode(style, sizeof(uint32_t));
            }

            if (value & BOX_SHADOW_COLOR) {
                items[0].type |= CSS_BOX_SHADOW_COLOR;
                items[0].color = *((css_color *) style->bytecode);
                advance_bytecode(style, sizeof(css_color));
            }

            if (value & BOX_SHADOW_INSET) {
                items[0].type |= CSS_BOX_SHADOW_INSET;
            }

            v = items[0].type;
        }
    }

    if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
            isInherit(opv))) {
        if (v == CSS_BOX_SHADOW_NONE || v == CSS_BOX_SHADOW_INHERIT) {
            if (items != NULL) {
                free(items);
            }
            return set_box_shadow(state->computed, v, 0, NULL);
        }
        return set_box_shadow(state->computed, v, count, items);
    }

    if (items != NULL) {
        free(items);
    }

    return CSS_OK;
}

css_error css__set_box_shadow_from_hint(const css_hint *hint,
        css_computed_style *style)
{
    (void)hint;
    return set_box_shadow(style, CSS_BOX_SHADOW_NONE, 0, NULL);
}

css_error css__initial_box_shadow(css_select_state *state)
{
    return set_box_shadow(state->computed, CSS_BOX_SHADOW_NONE, 0, NULL);
}

css_error css__compose_box_shadow(const css_computed_style *parent,
        const css_computed_style *child,
        css_computed_style *result)
{
    uint8_t type = get_box_shadow(child, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

    const css_computed_style *src = child;
    if (type == CSS_BOX_SHADOW_INHERIT) {
        src = parent;
        type = get_box_shadow(parent, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    }

    if (type == CSS_BOX_SHADOW_NONE || type == CSS_BOX_SHADOW_INHERIT) {
        return set_box_shadow(result, type, 0, NULL);
    }

    uint32_t count = get_box_shadow_count(src);
    const css_computed_box_shadow_item *items = get_box_shadow_items(src);
    if (count == 0 || items == NULL) {
        return set_box_shadow(result, CSS_BOX_SHADOW_NONE, 0, NULL);
    }

    css_computed_box_shadow_item *copy = malloc(count * sizeof(*copy));
    if (copy == NULL) {
        return CSS_NOMEM;
    }
    memcpy(copy, items, count * sizeof(*copy));

    return set_box_shadow(result, copy[0].type, count, copy);
}

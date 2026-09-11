/* CSS aspect-ratio cascade and composition. */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"

#include "select/properties/properties.h"

css_error css__cascade_aspect_ratio(uint32_t opv, css_style *style,
        css_select_state *state)
{
    uint16_t type = CSS_ASPECT_RATIO_INHERIT;
    css_fixed numerator = 0;
    css_fixed denominator = 0;

    if (!isInherit(opv)) {
        if (getValue(opv) == ASPECT_RATIO_SET) {
            type = CSS_ASPECT_RATIO_SET;
            numerator = *((css_fixed *)style->bytecode);
            advance_bytecode(style, sizeof(numerator));
            denominator = *((css_fixed *)style->bytecode);
            advance_bytecode(style, sizeof(denominator));
        } else {
            type = CSS_ASPECT_RATIO_AUTO;
        }
    }

    if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
            isInherit(opv))) {
        return set_aspect_ratio(state->computed, type,
                numerator, denominator);
    }
    return CSS_OK;
}

css_error css__set_aspect_ratio_from_hint(const css_hint *hint,
        css_computed_style *style)
{
    (void)hint;
    return set_aspect_ratio(style, CSS_ASPECT_RATIO_AUTO, 0, 0);
}

css_error css__initial_aspect_ratio(css_select_state *state)
{
    return set_aspect_ratio(state->computed, CSS_ASPECT_RATIO_AUTO, 0, 0);
}

css_error css__compose_aspect_ratio(const css_computed_style *parent,
        const css_computed_style *child, css_computed_style *result)
{
    css_fixed numerator = 0, denominator = 0;
    uint8_t type = get_aspect_ratio(child, &numerator, &denominator);

    if (type == CSS_ASPECT_RATIO_INHERIT)
        type = get_aspect_ratio(parent, &numerator, &denominator);

    return set_aspect_ratio(result, type, numerator, denominator);
}

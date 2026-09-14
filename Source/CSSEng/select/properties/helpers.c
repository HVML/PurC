/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *		  http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 */

#include <assert.h>
#include <string.h>
#include <stdint.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/properties/properties.h"
#include "select/propget.h"
#include "select/propset.h"
#include "utils/utils.h"

#include "select/properties/helpers.h"

#include "parse/language.h"   /* for css__calc_deep_copy, css__calc_destroy */

/* Forward declaration */
uint32_t css__cascade_transfer_calc(css_style *style,
		css_select_state *state, uint32_t opv, css_fixed calc_index_fixed);

/**
 * Destroy a calc() expression tree that is about to be overwritten.
 * Before storing a new calc value for a property, call this to reclaim
 * the old tree (identified by the property getter's current unit/length).
 * Prevents memory leak when multiple cascade rules overwrite the same
 * calc()-holding property.
 */
void
css__cascade_destroy_old_calc(css_computed_style *computed,
		css_length_getter getter)
{
	css_fixed old_length;
	css_unit old_unit;
	uint8_t old_type = getter(computed, &old_length, &old_unit);
	(void)old_type;

	if (old_unit == CSS_UNIT_CALC &&
			(uint32_t)old_length < computed->calc_expression_count) {
		css_calc_node *old_tree =
			computed->calc_expressions[(uint32_t)old_length];
		if (old_tree != NULL) {
			css__calc_destroy(old_tree);
			computed->calc_expressions[(uint32_t)old_length] = NULL;
		}
	}
}

css_error css__copy_computed_calc(const css_computed_style *source,
		css_computed_style *destination, uint32_t source_index,
		uint32_t *destination_index)
{
	if (source == NULL || destination == NULL || destination_index == NULL ||
			source->calc_expressions == NULL ||
			source_index >= source->calc_expression_count ||
			source->calc_expressions[source_index] == NULL) {
		return CSS_INVALID;
	}

	/* Each structured property owns its copied slot. Do not reuse an equal
	 * slot: existing overwrite paths destroy slots without reference counts. */
	css_calc_node *copy = css__calc_deep_copy(
			source->calc_expressions[source_index]);
	if (copy == NULL)
		return CSS_NOMEM;
	uint32_t slot = destination->calc_expression_count;
	css_calc_node **items = realloc(destination->calc_expressions,
			(slot + 1) * sizeof(*items));
	if (items == NULL) {
		css__calc_destroy(copy);
		return CSS_NOMEM;
	}
	destination->calc_expressions = items;
	destination->calc_expressions[slot] = copy;
	destination->calc_expression_count++;
	*destination_index = slot;
	return CSS_OK;
}

/* Useful helpers */

css_unit css__to_css_unit(uint32_t u)
{
	switch (u) {
	case UNIT_PX: return CSS_UNIT_PX;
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
	case UNIT_FR: return CSS_UNIT_FR;
	case UNIT_CALC: return CSS_UNIT_CALC;
	case UNIT_NUMBER: return CSS_UNIT_NUMBER;
	case UNIT_PCT: return CSS_UNIT_PCT;
	case UNIT_DEG: return CSS_UNIT_DEG;
	case UNIT_GRAD: return CSS_UNIT_GRAD;
	case UNIT_RAD: return CSS_UNIT_RAD;
	case UNIT_TURN: return CSS_UNIT_TURN;
	case UNIT_MS: return CSS_UNIT_MS;
	case UNIT_S: return CSS_UNIT_S;
	case UNIT_HZ: return CSS_UNIT_HZ;
	case UNIT_KHZ: return CSS_UNIT_KHZ;
	default:
		return CSS_UNIT_PX;
	}
}

/******************************************************************************
 * Utilities below here							      *
 ******************************************************************************/
css_error css__cascade_bg_border_color(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_color))
{
	uint16_t value = CSS_BACKGROUND_COLOR_INHERIT;
	css_color color = 0;

	assert(CSS_BACKGROUND_COLOR_INHERIT ==
	       (enum css_background_color_e)CSS_BORDER_COLOR_INHERIT);
	assert(CSS_BACKGROUND_COLOR_COLOR ==
	       (enum css_background_color_e)CSS_BORDER_COLOR_COLOR);
	assert(CSS_BACKGROUND_COLOR_CURRENT_COLOR ==
	       (enum css_background_color_e)CSS_BORDER_COLOR_CURRENT_COLOR);

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BACKGROUND_COLOR_TRANSPARENT:
			value = CSS_BACKGROUND_COLOR_COLOR;
			break;
		case BACKGROUND_COLOR_CURRENT_COLOR:
			value = CSS_BACKGROUND_COLOR_CURRENT_COLOR;
			break;
		case BACKGROUND_COLOR_SET:
			value = CSS_BACKGROUND_COLOR_COLOR;
			color = *((css_color *) style->bytecode);
			advance_bytecode(style, sizeof(color));
			break;
		}
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return fun(state->computed, value, color);
	}

	return CSS_OK;
}

css_error css__cascade_uri_none(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t,
				lwc_string *))
{
	uint16_t value = CSS_BACKGROUND_IMAGE_INHERIT;
	lwc_string *uri = NULL;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BACKGROUND_IMAGE_NONE:
			value = CSS_BACKGROUND_IMAGE_NONE;
			break;
		case BACKGROUND_IMAGE_URI:
			value = CSS_BACKGROUND_IMAGE_IMAGE;
			css__stylesheet_string_get(style->sheet, *((css_code_t *) style->bytecode), &uri);
			advance_bytecode(style, sizeof(css_code_t));
			break;
		}
	}

	/** \todo lose fun != NULL once all properties have set routines */
	if (fun != NULL && css__outranks_existing(getOpcode(opv),
			isImportant(opv), state, isInherit(opv))) {
		return fun(state->computed, value, uri);
	}

	return CSS_OK;
}

css_error css__cascade_border_style(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t))
{
	uint16_t value = CSS_BORDER_STYLE_INHERIT;

	UNUSED(style);

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BORDER_STYLE_NONE:
			value = CSS_BORDER_STYLE_NONE;
			break;
		case BORDER_STYLE_HIDDEN:
			value = CSS_BORDER_STYLE_HIDDEN;
			break;
		case BORDER_STYLE_DOTTED:
			value = CSS_BORDER_STYLE_DOTTED;
			break;
		case BORDER_STYLE_DASHED:
			value = CSS_BORDER_STYLE_DASHED;
			break;
		case BORDER_STYLE_SOLID:
			value = CSS_BORDER_STYLE_SOLID;
			break;
		case BORDER_STYLE_DOUBLE:
			value = CSS_BORDER_STYLE_DOUBLE;
			break;
		case BORDER_STYLE_GROOVE:
			value = CSS_BORDER_STYLE_GROOVE;
			break;
		case BORDER_STYLE_RIDGE:
			value = CSS_BORDER_STYLE_RIDGE;
			break;
		case BORDER_STYLE_INSET:
			value = CSS_BORDER_STYLE_INSET;
			break;
		case BORDER_STYLE_OUTSET:
			value = CSS_BORDER_STYLE_OUTSET;
			break;
		}
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		return fun(state->computed, value);
	}

	return CSS_OK;
}

css_error css__cascade_border_width(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_fixed,
				css_unit),
		css_length_getter getter)
{
	uint16_t value = CSS_BORDER_WIDTH_INHERIT;
	css_fixed length = 0;
	uint32_t unit = UNIT_PX;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BORDER_WIDTH_SET:
			value = CSS_BORDER_WIDTH_WIDTH;
			length = *((css_fixed *) style->bytecode);
			advance_bytecode(style, sizeof(length));
			unit = *((uint32_t *) style->bytecode);
			advance_bytecode(style, sizeof(unit));
			break;
		case BORDER_WIDTH_THIN:
			value = CSS_BORDER_WIDTH_THIN;
			break;
		case BORDER_WIDTH_MEDIUM:
			value = CSS_BORDER_WIDTH_MEDIUM;
			break;
		case BORDER_WIDTH_THICK:
			value = CSS_BORDER_WIDTH_THICK;
			break;
		}
	}

	unit = css__to_css_unit(unit);

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		/* For calc(): reclaim old tree, then transfer_calc() copies the
		 * new tree into computed and returns the computed-local calc_index.
		 * Store this index so css_computed_style_get_calc finds the tree. */
		css_fixed stored_length = length;
		if (unit == CSS_UNIT_CALC) {
			if (getter != NULL)
				css__cascade_destroy_old_calc(state->computed, getter);
			stored_length = (css_fixed)css__cascade_transfer_calc(style, state, opv, length);
			if ((uint32_t)stored_length == UINT32_MAX) {
				/* transfer_calc failed */
				return CSS_INVALID;
			}
		}
		return fun(state->computed, value, stored_length, unit);
	}

	return CSS_OK;
}

css_error css__cascade_length_auto(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_fixed,
				css_unit),
		css_length_getter getter)
{
	uint16_t value = CSS_BOTTOM_INHERIT;
	css_fixed length = 0;
	uint32_t unit = UNIT_PX;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BOTTOM_SET:
			value = CSS_BOTTOM_SET;
			length = *((css_fixed *) style->bytecode);
			advance_bytecode(style, sizeof(length));
			unit = *((uint32_t *) style->bytecode);
			advance_bytecode(style, sizeof(unit));
			break;
		case BOTTOM_AUTO:
			value = CSS_BOTTOM_AUTO;
			break;
		}
	}

	unit = css__to_css_unit(unit);

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		/* For calc(): reclaim old tree, then transfer_calc() copies the
		 * new tree into computed and returns the computed-local calc_index.
		 * Store this index so css_computed_style_get_calc finds the tree. */
		css_fixed stored_length = length;
		if (unit == CSS_UNIT_CALC) {
			if (getter != NULL)
				css__cascade_destroy_old_calc(state->computed, getter);
			stored_length = (css_fixed)css__cascade_transfer_calc(style, state, opv, length);
			if ((uint32_t)stored_length == UINT32_MAX) {
				/* transfer_calc failed */
				return CSS_INVALID;
			}
		}
		return fun(state->computed, value, stored_length, unit);
	}

	return CSS_OK;
}

css_error css__cascade_length_normal(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_fixed,
				css_unit),
		css_length_getter getter)
{
	uint16_t value = CSS_LETTER_SPACING_INHERIT;
	css_fixed length = 0;
	uint32_t unit = UNIT_PX;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case LETTER_SPACING_SET:
			value = CSS_LETTER_SPACING_SET;
			length = *((css_fixed *) style->bytecode);
			advance_bytecode(style, sizeof(length));
			unit = *((uint32_t *) style->bytecode);
			advance_bytecode(style, sizeof(unit));
			break;
		case LETTER_SPACING_NORMAL:
			value = CSS_LETTER_SPACING_NORMAL;
			break;
		}
	}

	unit = css__to_css_unit(unit);

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		/* For calc(): reclaim old tree, then transfer_calc() copies the
		 * new tree into computed and returns the computed-local calc_index.
		 * Store this index so css_computed_style_get_calc finds the tree. */
		css_fixed stored_length = length;
		if (unit == CSS_UNIT_CALC) {
			if (getter != NULL)
				css__cascade_destroy_old_calc(state->computed, getter);
			stored_length = (css_fixed)css__cascade_transfer_calc(style, state, opv, length);
			if ((uint32_t)stored_length == UINT32_MAX) {
				/* transfer_calc failed */
				return CSS_INVALID;
			}
		}
		return fun(state->computed, value, stored_length, unit);
	}

	return CSS_OK;
}

css_error css__cascade_length_none(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_fixed,
				css_unit),
		css_length_getter getter)
{
	uint16_t value = CSS_MAX_HEIGHT_INHERIT;
	css_fixed length = 0;
	uint32_t unit = UNIT_PX;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case MAX_HEIGHT_SET:
			value = CSS_MAX_HEIGHT_SET;
			length = *((css_fixed *) style->bytecode);
			advance_bytecode(style, sizeof(length));
			unit = *((uint32_t *) style->bytecode);
			advance_bytecode(style, sizeof(unit));
			break;
		case MAX_HEIGHT_NONE:
			value = CSS_MAX_HEIGHT_NONE;
			break;
		}
	}

	unit = css__to_css_unit(unit);

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		/* For calc(): reclaim old tree, then transfer_calc() copies the
		 * new tree into computed and returns the computed-local calc_index.
		 * Store this index so css_computed_style_get_calc finds the tree. */
		css_fixed stored_length = length;
		if (unit == CSS_UNIT_CALC) {
			if (getter != NULL)
				css__cascade_destroy_old_calc(state->computed, getter);
			stored_length = (css_fixed)css__cascade_transfer_calc(style, state, opv, length);
			if ((uint32_t)stored_length == UINT32_MAX) {
				/* transfer_calc failed */
				return CSS_INVALID;
			}
		}
		return fun(state->computed, value, stored_length, unit);
	}

	return CSS_OK;
}

css_error css__cascade_length(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_fixed,
				css_unit),
		css_length_getter getter)
{
	uint16_t value = CSS_MIN_HEIGHT_INHERIT;
	css_fixed length = 0;
	uint32_t unit = UNIT_PX;

	if (isInherit(opv) == false) {
		value = CSS_MIN_HEIGHT_SET;
		length = *((css_fixed *) style->bytecode);
		advance_bytecode(style, sizeof(length));
		unit = *((uint32_t *) style->bytecode);
		advance_bytecode(style, sizeof(unit));
	}

	unit = css__to_css_unit(unit);

	/** \todo lose fun != NULL once all properties have set routines */
	if (fun != NULL && css__outranks_existing(getOpcode(opv),
			isImportant(opv), state, isInherit(opv))) {
		/* For calc(): reclaim old tree, then transfer_calc() copies the
		 * new tree into computed and returns the computed-local calc_index.
		 * Store this index so css_computed_style_get_calc finds the tree. */
		css_fixed stored_length = length;
		if (unit == CSS_UNIT_CALC) {
			if (getter != NULL)
				css__cascade_destroy_old_calc(state->computed, getter);
			stored_length = (css_fixed)css__cascade_transfer_calc(style, state, opv, length);
			if ((uint32_t)stored_length == UINT32_MAX) {
				/* transfer_calc failed */
				return CSS_INVALID;
			}
		}
		return fun(state->computed, value, stored_length, unit);
	}

	return CSS_OK;
}

/**
 * Transfer calc() expression tree from parsed style to computed style.
 * Allocates a computed-local monotonic calc_index, deep copies the tree,
 * and returns the index for the caller to store in the scalar member.
 *
 * \return  computed-local calc_index on success,
 *          UINT32_MAX on failure (invalid input, OOM, etc.)
 *
 * Implements reclaim-on-overwrite: before storing a new tree for the same
 * property, the caller should have destroyed the previously stored tree
 * (identified by the old scalar's length field when unit == CSS_UNIT_CALC).
 */
uint32_t css__cascade_transfer_calc(css_style *style,
		css_select_state *state, uint32_t opv, css_fixed calc_index_fixed)
{
	uint32_t calc_index = (uint32_t)calc_index_fixed;
	UNUSED(opv);

	if (style->sheet == NULL || style->sheet->calc_trees == NULL ||
			calc_index >= style->sheet->calc_tree_count)
		return UINT32_MAX;

	css_calc_node *original = style->sheet->calc_trees[calc_index];
	if (original == NULL)
		return UINT32_MAX;

	/* Deep copy the calc tree so the original can be freed safely */
	css_calc_node *copy = css__calc_deep_copy(original);
	if (copy == NULL)
		return UINT32_MAX;

	/* Grow the calc_expressions array with a sequential slot.
	 * realloc(NULL, n) acts as malloc(n) on first call, so no
	 * separate initial allocation is needed. Slot numbers are
	 * compact (0, 1, 2, ...) with no gaps — every index is valid. */
	uint32_t slot = state->computed->calc_expression_count;
	uint32_t new_count = slot + 1;
	css_calc_node **new_arr = realloc(state->computed->calc_expressions,
			new_count * sizeof(css_calc_node*));
	if (new_arr == NULL) {
		css__calc_destroy(copy);
		return UINT32_MAX;
	}
	new_arr[slot] = NULL;
	state->computed->calc_expressions = new_arr;
	state->computed->calc_expression_count = new_count;
	state->computed->calc_expressions[slot] = copy;

	/* Return the computed-local monotonic calc_index for the caller
	 * to store in the property's scalar length member. */
	return slot;
}

css_error css__cascade_number(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t, css_fixed))
{
	uint16_t value = 0;
	css_fixed length = 0;

	/** \todo values */

	if (isInherit(opv) == false) {
		value = 0;
		length = *((css_fixed *) style->bytecode);
		advance_bytecode(style, sizeof(length));
	}

	/** \todo lose fun != NULL once all properties have set routines */
	if (fun != NULL && css__outranks_existing(getOpcode(opv),
			isImportant(opv), state, isInherit(opv))) {
		return fun(state->computed, value, length);
	}

	return CSS_OK;
}

css_error css__cascade_page_break_after_before_inside(uint32_t opv,
		css_style *style, css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t))
{
	uint16_t value = CSS_PAGE_BREAK_AFTER_INHERIT;

	UNUSED(style);

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case PAGE_BREAK_AFTER_AUTO:
			value = CSS_PAGE_BREAK_AFTER_AUTO;
			break;
		case PAGE_BREAK_AFTER_ALWAYS:
			value = CSS_PAGE_BREAK_AFTER_ALWAYS;
			break;
		case PAGE_BREAK_AFTER_AVOID:
			value = CSS_PAGE_BREAK_AFTER_AVOID;
			break;
		case PAGE_BREAK_AFTER_LEFT:
			value = CSS_PAGE_BREAK_AFTER_LEFT;
			break;
		case PAGE_BREAK_AFTER_RIGHT:
			value = CSS_PAGE_BREAK_AFTER_RIGHT;
			break;
		}
	}

	/** \todo lose fun != NULL */
	if (fun != NULL && css__outranks_existing(getOpcode(opv),
			isImportant(opv), state, isInherit(opv))) {
		return fun(state->computed, value);
	}

	return CSS_OK;
}

css_error css__cascade_break_after_before_inside(uint32_t opv,
		css_style *style, css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t))
{
	uint16_t value = CSS_BREAK_AFTER_AUTO;

	UNUSED(style);

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case BREAK_AFTER_AUTO:
			value = CSS_BREAK_AFTER_AUTO;
			break;
		case BREAK_AFTER_ALWAYS:
			value = CSS_BREAK_AFTER_ALWAYS;
			break;
		case BREAK_AFTER_AVOID:
			value = CSS_BREAK_AFTER_AVOID;
			break;
		case BREAK_AFTER_LEFT:
			value = CSS_BREAK_AFTER_LEFT;
			break;
		case BREAK_AFTER_RIGHT:
			value = CSS_BREAK_AFTER_RIGHT;
			break;
		case BREAK_AFTER_PAGE:
			value = CSS_BREAK_AFTER_PAGE;
			break;
		case BREAK_AFTER_COLUMN:
			value = CSS_BREAK_AFTER_COLUMN;
			break;
		case BREAK_AFTER_AVOID_PAGE:
			value = CSS_BREAK_AFTER_AVOID_PAGE;
			break;
		case BREAK_AFTER_AVOID_COLUMN:
			value = CSS_BREAK_AFTER_AVOID_COLUMN;
			break;
		}
	}

	/** \todo lose fun != NULL */
	if (fun != NULL && css__outranks_existing(getOpcode(opv),
			isImportant(opv), state, isInherit(opv))) {
		return fun(state->computed, value);
	}

	return CSS_OK;
}

css_error css__cascade_counter_increment_reset(uint32_t opv, css_style *style,
		css_select_state *state,
		css_error (*fun)(css_computed_style *, uint8_t,
				css_computed_counter *))
{
	uint16_t value = CSS_COUNTER_INCREMENT_INHERIT;
	css_computed_counter *counters = NULL;
	uint32_t n_counters = 0;

	if (isInherit(opv) == false) {
		switch (getValue(opv)) {
		case COUNTER_INCREMENT_NAMED:
		{
			uint32_t v = getValue(opv);

			while (v != COUNTER_INCREMENT_NONE) {
				css_computed_counter *temp;
				lwc_string *name;
				css_fixed val = 0;

				css__stylesheet_string_get(style->sheet, *((css_code_t *) style->bytecode), &name);
				advance_bytecode(style, sizeof(css_code_t));

				val = *((css_fixed *) style->bytecode);
				advance_bytecode(style, sizeof(css_code_t));

				temp = realloc(counters,
						(n_counters + 1) *
						sizeof(css_computed_counter));
				if (temp == NULL) {
					if (counters != NULL) {
						free(counters);
					}
					return CSS_NOMEM;
				}

				counters = temp;

				counters[n_counters].name = name;
				counters[n_counters].value = val;

				n_counters++;

				v = *((uint32_t *) style->bytecode);
				advance_bytecode(style, sizeof(css_code_t));
			}
			value = CSS_COUNTER_INCREMENT_NAMED;
		}
			break;
		case COUNTER_INCREMENT_NONE:
			value = CSS_COUNTER_INCREMENT_NONE;
			break;
		}
	}

	/* If we have some counters, terminate the array with a blank entry */
	if (n_counters > 0) {
		css_computed_counter *temp;

		temp = realloc(counters, (n_counters + 1) *
				sizeof(css_computed_counter));
		if (temp == NULL) {
			free(counters);
			return CSS_NOMEM;
		}

		counters = temp;

		counters[n_counters].name = NULL;
		counters[n_counters].value = 0;
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		css_error error;
		error = fun(state->computed, value, counters);
		if (error != CSS_OK && n_counters > 0)
			free(counters);

		return error;
	} else if (n_counters > 0) {
		free(counters);
	}

	return CSS_OK;
}

/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error set_grid_template_areas(css_computed_style *style, uint8_t type, lwc_string **areas);
uint8_t get_grid_template_areas(const css_computed_style *style, lwc_string ***areas);

css_error css__cascade_grid_template_areas(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint16_t value = CSS_GRID_TEMPLATE_AREAS_INHERIT;
	lwc_string **areas = NULL;
	uint32_t n_areas = 0;

	if (isInherit(opv) == false) {
		uint32_t v = getValue(opv);

		if (v == GRID_TEMPLATE_AREAS_NONE) {
			value = CSS_GRID_TEMPLATE_AREAS_NONE;
		} else {
			value = CSS_GRID_TEMPLATE_AREAS_STRING;

			while (v != GRID_TEMPLATE_AREAS_NONE) {
				lwc_string *row;
				lwc_string **temp;

				css__stylesheet_string_get(style->sheet,
						*((css_code_t *) style->bytecode),
						&row);
				advance_bytecode(style, sizeof(css_code_t));

				temp = realloc(areas,
						(n_areas + 1) * sizeof(lwc_string *));
				if (temp == NULL) {
					if (areas != NULL) {
						free(areas);
					}
					return CSS_NOMEM;
				}

				areas = temp;
				areas[n_areas++] = row;

				v = *((uint32_t *) style->bytecode);
				advance_bytecode(style, sizeof(v));
			}
		}
	}

	if (n_areas > 0) {
		lwc_string **temp;

		temp = realloc(areas, (n_areas + 1) * sizeof(lwc_string *));
		if (temp == NULL) {
			free(areas);
			return CSS_NOMEM;
		}

		areas = temp;
		areas[n_areas] = NULL;
	}

	if (css__outranks_existing(getOpcode(opv), isImportant(opv), state,
			isInherit(opv))) {
		css_error error;

		error = set_grid_template_areas(state->computed, value, areas);
		if (error != CSS_OK && areas != NULL)
			free(areas);

		return error;
	} else {
		if (areas != NULL)
			free(areas);
	}

	return CSS_OK;
}

css_error css__set_grid_template_areas_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	lwc_string **item;
	css_error error;

	error = set_grid_template_areas(style, hint->status, hint->data.strings);

	for (item = hint->data.strings;
			item != NULL && (*item) != NULL; item++) {
		lwc_string_unref(*item);
	}

	if (error != CSS_OK && hint->data.strings != NULL)
		free(hint->data.strings);

	return error;
}

css_error css__initial_grid_template_areas(css_select_state *state)
{
	return set_grid_template_areas(state->computed,
			CSS_GRID_TEMPLATE_AREAS_NONE, NULL);
}

css_error css__compose_grid_template_areas(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_error error;
	lwc_string **areas = NULL;
	uint8_t type = get_grid_template_areas(child, &areas);

	if (type == CSS_GRID_TEMPLATE_AREAS_INHERIT || result != child) {
		size_t n_areas = 0;
		lwc_string **copy = NULL;

		if (type == CSS_GRID_TEMPLATE_AREAS_INHERIT) {
			type = get_grid_template_areas(parent, &areas);
		}

		if (areas != NULL) {
			lwc_string **i;

			for (i = areas; (*i) != NULL; i++)
				n_areas++;

			copy = malloc((n_areas + 1) * sizeof(lwc_string *));
			if (copy == NULL)
				return CSS_NOMEM;

			memcpy(copy, areas, (n_areas + 1) * sizeof(lwc_string *));
		}

		error = set_grid_template_areas(result, type, copy);
		if (error != CSS_OK && copy != NULL)
			free(copy);

		return error;
	}

	return CSS_OK;
}


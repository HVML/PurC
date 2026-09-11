/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 *
 * Copyright 2015 Michael Drake <tlsa@netsurf-browser.org>
 */

#include <string.h>

#include "select/arena.h"
#include "select/arena_hash.h"
#include "select/computed.h"
#include "parse/language.h"

#define TU_SIZE 3037
#define TS_SIZE 5101

struct css_computed_style *table_s[TS_SIZE];


static inline uint32_t css__arena_hash_style(struct css_computed_style *s)
{
	uint32_t hash = css__arena_hash((const uint8_t *) &s->i, sizeof(s->i));
	/* Mix in counts to reduce collisions */
	hash ^= s->box_shadow_count * 0x9e3779b9;
	hash ^= s->transform_count * 0x85ebca6b;
	if (s->border_radii != NULL)
		hash ^= css__arena_hash((const uint8_t *)s->border_radii,
				sizeof(*s->border_radii));
	if (s->text_shadows != NULL)
		hash ^= css__arena_hash((const uint8_t *)s->text_shadows,
				sizeof(*s->text_shadows)+s->text_shadows->count*sizeof(s->text_shadows->items[0]));
	hash ^= s->var_ref_count * 0x9e3779b9;
	hash ^= s->prop_specificity_count * 0x9e3779b9;
	hash ^= (s->background_gradients ? s->background_gradients->count : 0)
			* 0x9e3779b9;
	return hash;
}


static inline bool arena__compare_computed_content_item(
		const struct css_computed_content_item *a,
		const struct css_computed_content_item *b)
{
	if (a == NULL && b == NULL) {
		return true;

	} else if (a == NULL || b == NULL) {
		return false;
	}

	if (a->type != b->type) {
		return false;
	}

	return memcmp(a, b, sizeof(struct css_computed_content_item)) == 0;
}


static inline bool arena__compare_css_computed_counter(
		const struct css_computed_counter *a,
		const struct css_computed_counter *b)
{
	bool match;

	if (a == NULL && b == NULL) {
		return true;

	} else if (a == NULL || b == NULL) {
		return false;
	}

	if (a->value == b->value &&
			lwc_string_isequal(a->name, b->name,
					&match) == lwc_error_ok &&
			match == true) {
		return true;
	}

	return false;
}

static inline bool arena__compare_string_list(
		lwc_string **a,
		lwc_string **b)
{
	if (a == NULL && b == NULL) {
		return true;

	} else if (a == NULL || b == NULL) {
		return false;
	}

	while (*a != NULL && *b != NULL) {
		bool match;

		if (lwc_string_isequal(*a, *b, &match) != lwc_error_ok ||
				match == false) {
			return false;
		}

		a++;
		b++;
	}

	if (*a != *b) {
		return false;
	}

	return true;
}

static inline bool arena__compare_box_shadow(
		const struct css_computed_box_shadow_item *a_items, uint32_t a_count,
		const struct css_computed_box_shadow_item *b_items, uint32_t b_count)
{
	if (a_count == 0 && b_count == 0) {
		return true;
	}

	if (a_count != b_count) {
		return false;
	}

	if (a_items == NULL && b_items == NULL) {
		return true;
	} else if (a_items == NULL || b_items == NULL) {
		return false;
	}

	for (uint32_t i = 0; i < a_count; i++) {
		const struct css_computed_box_shadow_item *a = &a_items[i];
		const struct css_computed_box_shadow_item *b = &b_items[i];

		if (a->type != b->type ||
				a->offset_x != b->offset_x ||
				a->offset_x_unit != b->offset_x_unit ||
				a->offset_y != b->offset_y ||
				a->offset_y_unit != b->offset_y_unit ||
				a->blur != b->blur ||
				a->blur_unit != b->blur_unit ||
				a->spread != b->spread ||
				a->spread_unit != b->spread_unit ||
				a->color != b->color) {
			return false;
		}
	}

	return true;
}

static inline bool arena__compare_custom_properties(
		const struct css_computed_custom_property_item *a_items, uint32_t a_count,
		const struct css_computed_custom_property_item *b_items, uint32_t b_count)
{
	if (a_count == 0 && b_count == 0) {
		return true;
	}

	if (a_count != b_count) {
		return false;
	}

	if (a_items == NULL && b_items == NULL) {
		return true;
	} else if (a_items == NULL || b_items == NULL) {
		return false;
	}

	for (uint32_t i = 0; i < a_count; i++) {
		const struct css_computed_custom_property_item *a = &a_items[i];
		const struct css_computed_custom_property_item *b = &b_items[i];
		bool match = false;

		if (a->specificity != b->specificity ||
				a->origin != b->origin ||
				a->important != b->important) {
			return false;
		}

		if (a->name == NULL && b->name == NULL) {
		} else if (a->name == NULL || b->name == NULL) {
			return false;
		} else if (lwc_string_isequal(a->name, b->name, &match) != lwc_error_ok || match == false) {
			return false;
		}

		if (a->value == NULL && b->value == NULL) {
		} else if (a->value == NULL || b->value == NULL) {
			return false;
		} else if (lwc_string_isequal(a->value, b->value, &match) != lwc_error_ok || match == false) {
			return false;
		}
	}

	return true;
}

static inline bool arena__compare_var_refs(
		const struct css_computed_var_ref_item *a_items, uint32_t a_count,
		const struct css_computed_var_ref_item *b_items, uint32_t b_count)
{
	if (a_count == 0 && b_count == 0) {
		return true;
	}

	if (a_count != b_count) {
		return false;
	}

	if (a_items == NULL && b_items == NULL) {
		return true;
	} else if (a_items == NULL || b_items == NULL) {
		return false;
	}

	for (uint32_t i = 0; i < a_count; i++) {
		const struct css_computed_var_ref_item *a = &a_items[i];
		const struct css_computed_var_ref_item *b = &b_items[i];
		bool match = false;

		if (a->property_name == NULL && b->property_name == NULL) {
		} else if (a->property_name == NULL || b->property_name == NULL) {
			return false;
		} else if (lwc_string_isequal(a->property_name, b->property_name, &match) != lwc_error_ok || match == false) {
			return false;
		}

		if (a->value == NULL && b->value == NULL) {
		} else if (a->value == NULL || b->value == NULL) {
			return false;
		} else if (lwc_string_isequal(a->value, b->value, &match) != lwc_error_ok || match == false) {
			return false;
		}

		if (a->property_index != b->property_index ||
		    a->specificity != b->specificity ||
		    a->important != b->important ||
		    a->origin != b->origin) {
			return false;
		}
	}

	return true;
}

static inline bool arena__compare_prop_specificity_map(
		const css_computed_prop_specificity *a_items, uint32_t a_count,
		const css_computed_prop_specificity *b_items, uint32_t b_count)
{
	if (a_count == 0 && b_count == 0) {
		return true;
	}

	if (a_count != b_count) {
		return false;
	}

	if (a_items == NULL && b_items == NULL) {
		return true;
	} else if (a_items == NULL || b_items == NULL) {
		return false;
	}

	return memcmp(a_items, b_items,
			a_count * sizeof(css_computed_prop_specificity)) == 0;
}

bool css__arena_style_is_equal(
		struct css_computed_style *a,
		struct css_computed_style *b)
{
	if (memcmp(&a->i, &b->i, sizeof(struct css_computed_style_i)) != 0) {
		return false;
	}

	if (!arena__compare_string_list(
			a->font_family,
			b->font_family)) {
		return false;
	}

	if (!arena__compare_css_computed_counter(
			a->counter_increment,
			b->counter_increment)) {
		return false;
	}

	if (!arena__compare_css_computed_counter(
			a->counter_reset,
			b->counter_reset)) {
		return false;
	}

	if (!arena__compare_computed_content_item(
			a->content,
			b->content)) {
		return false;
	}

	if (!arena__compare_string_list(
			a->cursor,
			b->cursor)) {
		return false;
	}

	if (!arena__compare_string_list(
			a->quotes,
			b->quotes)) {
		return false;
	}

	if (!arena__compare_box_shadow(
			a->box_shadow, a->box_shadow_count,
			b->box_shadow, b->box_shadow_count)) {
		return false;
	}
	if ((a->border_radii == NULL) != (b->border_radii == NULL) ||
			(a->border_radii != NULL && memcmp(a->border_radii, b->border_radii,
			 sizeof(*a->border_radii)) != 0)) return false;
	if ((a->text_shadows == NULL)!=(b->text_shadows == NULL)) return false;
	if (a->text_shadows && (a->text_shadows->count!=b->text_shadows->count ||
		memcmp(a->text_shadows->items,b->text_shadows->items,
		a->text_shadows->count*sizeof(a->text_shadows->items[0]))!=0)) return false;

	if (a->transform_count != b->transform_count ||
			(a->transform_count != 0 &&
			 (a->transforms == NULL || b->transforms == NULL ||
			  memcmp(a->transforms, b->transforms,
				a->transform_count * sizeof(*a->transforms)) != 0))) {
		return false;
	}

	if (!arena__compare_custom_properties(
			a->custom_properties, a->custom_property_count,
			b->custom_properties, b->custom_property_count)) {
		return false;
	}

	if (!arena__compare_var_refs(
			a->var_refs, a->var_ref_count,
			b->var_refs, b->var_ref_count)) {
		return false;
	}

	if (!arena__compare_prop_specificity_map(
			a->prop_specificity_map, a->prop_specificity_count,
			b->prop_specificity_map, b->prop_specificity_count)) {
		return false;
	}

	if (a->calc_expression_count != b->calc_expression_count) {
		return false;
	}
	if (a->calc_expressions != NULL && b->calc_expressions == NULL) {
		return false;
	}
	if (a->calc_expressions == NULL && b->calc_expressions != NULL) {
		return false;
	}
	if (a->calc_expressions != NULL) {
		for (uint32_t i = 0; i < a->calc_expression_count; i++) {
			if (!css__calc_is_equal(a->calc_expressions[i], b->calc_expressions[i])) {
				return false;
			}
		}
	}

	/* Compare background gradients */
	uint32_t a_gradient_count = a->background_gradients
			? a->background_gradients->count : 0;
	uint32_t b_gradient_count = b->background_gradients
			? b->background_gradients->count : 0;
	if (a_gradient_count != b_gradient_count) {
		return false;
	}
	if (a->background_gradients == NULL && b->background_gradients == NULL) {
		/* both NULL, equal */
	} else if (a->background_gradients == NULL || b->background_gradients == NULL) {
		return false;
	} else {
		for (uint32_t i = 0; i < a_gradient_count; i++) {
			const css_gradient *ga = &a->background_gradients->gradients[i];
			const css_gradient *gb = &b->background_gradients->gradients[i];

			if (ga->type != gb->type)
				return false;

			/* Compare type-specific fields */
			switch (ga->type) {
			case CSS_GRADIENT_TYPE_LINEAR:
				if (ga->linear.angle != gb->linear.angle ||
				    ga->linear.angle_unit != gb->linear.angle_unit ||
				    ga->linear.repeating != gb->linear.repeating ||
				    ga->linear.num_stops != gb->linear.num_stops)
					return false;
				for (uint32_t j = 0; j < ga->linear.num_stops; j++) {
					const css_gradient_stop *sa = &ga->linear.stops[j];
					const css_gradient_stop *sb = &gb->linear.stops[j];
					if (sa->color != sb->color ||
					    sa->position != sb->position ||
					    sa->unit != sb->unit ||
					    sa->has_position != sb->has_position ||
					    sa->second_position != sb->second_position ||
					    sa->second_unit != sb->second_unit ||
					    sa->has_second_position != sb->has_second_position ||
					    sa->hint != sb->hint ||
					    sa->hint_unit != sb->hint_unit ||
					    sa->has_hint != sb->has_hint)
						return false;
				}
				break;
			case CSS_GRADIENT_TYPE_RADIAL:
				if (ga->radial.shape != gb->radial.shape ||
				    ga->radial.size != gb->radial.size ||
				    ga->radial.size_x != gb->radial.size_x ||
				    ga->radial.size_y != gb->radial.size_y ||
				    ga->radial.size_x_unit != gb->radial.size_x_unit ||
				    ga->radial.size_y_unit != gb->radial.size_y_unit ||
				    ga->radial.pos_x != gb->radial.pos_x ||
				    ga->radial.pos_y != gb->radial.pos_y ||
				    ga->radial.pos_x_unit != gb->radial.pos_x_unit ||
				    ga->radial.pos_y_unit != gb->radial.pos_y_unit ||
				    ga->radial.pos_x_anchor != gb->radial.pos_x_anchor ||
				    ga->radial.pos_y_anchor != gb->radial.pos_y_anchor ||
				    ga->radial.repeating != gb->radial.repeating ||
				    ga->radial.num_stops != gb->radial.num_stops)
					return false;
				for (uint32_t j = 0; j < ga->radial.num_stops; j++) {
					const css_gradient_stop *sa = &ga->radial.stops[j];
					const css_gradient_stop *sb = &gb->radial.stops[j];
					if (sa->color != sb->color ||
					    sa->position != sb->position ||
					    sa->unit != sb->unit ||
					    sa->has_position != sb->has_position ||
					    sa->second_position != sb->second_position ||
					    sa->second_unit != sb->second_unit ||
					    sa->has_second_position != sb->has_second_position ||
					    sa->hint != sb->hint ||
					    sa->hint_unit != sb->hint_unit ||
					    sa->has_hint != sb->has_hint)
						return false;
				}
				break;
			case CSS_GRADIENT_TYPE_CONIC:
				if (ga->conic.angle != gb->conic.angle ||
				    ga->conic.angle_unit != gb->conic.angle_unit ||
				    ga->conic.pos_x != gb->conic.pos_x ||
				    ga->conic.pos_y != gb->conic.pos_y ||
				    ga->conic.pos_x_unit != gb->conic.pos_x_unit ||
				    ga->conic.pos_y_unit != gb->conic.pos_y_unit ||
				    ga->conic.pos_x_anchor != gb->conic.pos_x_anchor ||
				    ga->conic.pos_y_anchor != gb->conic.pos_y_anchor ||
				    ga->conic.repeating != gb->conic.repeating ||
				    ga->conic.num_stops != gb->conic.num_stops)
					return false;
				for (uint32_t j = 0; j < ga->conic.num_stops; j++) {
					const css_gradient_stop *sa = &ga->conic.stops[j];
					const css_gradient_stop *sb = &gb->conic.stops[j];
					if (sa->color != sb->color ||
					    sa->position != sb->position ||
					    sa->unit != sb->unit ||
					    sa->has_position != sb->has_position ||
					    sa->second_position != sb->second_position ||
					    sa->second_unit != sb->second_unit ||
					    sa->has_second_position != sb->has_second_position ||
					    sa->hint != sb->hint ||
					    sa->hint_unit != sb->hint_unit ||
					    sa->has_hint != sb->has_hint)
						return false;
				}
				break;
			default:
				return false;
			}
		}
	}

	return true;
}


/* Internally exported function, documented in src/select/arena.h */
css_error css__arena_intern_style(struct css_computed_style **style)
{
	struct css_computed_style *s = *style;
	uint32_t hash, index;

	/* Don't try to intern an already-interned computed style */
	if (s->count != 0) {
		return CSS_BADPARM;
	}

	/* Need to intern the style block */
	hash = css__arena_hash_style(s);
	index = hash % TS_SIZE;
	s->bin = index;

	if (table_s[index] == NULL) {
		/* Can just insert */
		table_s[index] = s;
		s->count = 1;
	} else {
		/* Check for existing */
		struct css_computed_style *l = table_s[index];
		struct css_computed_style *existing = NULL;

		do {
			if (css__arena_style_is_equal(l, s)) {
				existing = l;
				break;
			}
			l = l->next;
		} while (l != NULL);

		if (existing != NULL) {
			css_computed_style_destroy(s);
			existing->count++;
			*style = existing;
		} else {
			/* Add to list */
			s->next = table_s[index];
			table_s[index] = s;
			s->count = 1;
		}
	}

	return CSS_OK;
}


/* Internally exported function, documented in src/select/arena.h */
enum css_error css__arena_remove_style(struct css_computed_style *style)
{
	uint32_t index = style->bin;

	if (table_s[index] == NULL) {
		return CSS_BADPARM;

	} else {
		/* Check for existing */
		struct css_computed_style *l = table_s[index];
		struct css_computed_style *existing = NULL;
		struct css_computed_style *prev = NULL;

		do {
			if (css__arena_style_is_equal(l, style)) {
				existing = l;
				break;
			}
			prev = l;
			l = l->next;
		} while (l != NULL);

		if (existing != NULL) {
			if (prev != NULL) {
				prev->next = existing->next;
			} else {
				table_s[index] = existing->next;
			}
		} else {
			return CSS_BADPARM;
		}
	}

	return CSS_OK;
}

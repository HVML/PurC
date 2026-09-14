/*
 * This file is part of CSSEng
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 * Copyright (C) 2021 Beijing FMSoft Technologies Co., Ltd.
 */

#ifndef libcss_computed_h_
#define libcss_computed_h_

#include "csseng-wapcaplet.h"
#include "csseng-errors.h"
#include "csseng-functypes.h"
#include "csseng-properties.h"
#include "csseng-types.h"

#if defined(__GNUC__) || defined(__clang__)
    #define restrict __restrict__
#elif defined(_MSC_VER)
    #define restrict __restrict
#else
    #define restrict
#endif

#ifdef __cplusplus
extern "C" {
#endif

struct css_hint;
struct css_select_handler;
typedef struct css_computed_style css_computed_style;

typedef struct css_computed_counter {
	lwc_string *name;
	css_fixed value;
} css_computed_counter;

typedef struct css_computed_clip_rect {
	css_fixed top;
	css_fixed right;
	css_fixed bottom;
	css_fixed left;

	css_unit tunit;
	css_unit runit;
	css_unit bunit;
	css_unit lunit;

	bool top_auto;
	bool right_auto;
	bool bottom_auto;
	bool left_auto;
} css_computed_clip_rect;

enum css_computed_content_type {
	CSS_COMPUTED_CONTENT_NONE		= 0,
	CSS_COMPUTED_CONTENT_STRING		= 1,
	CSS_COMPUTED_CONTENT_URI		= 2,
	CSS_COMPUTED_CONTENT_COUNTER		= 3,
	CSS_COMPUTED_CONTENT_COUNTERS		= 4,
	CSS_COMPUTED_CONTENT_ATTR		= 5,
	CSS_COMPUTED_CONTENT_OPEN_QUOTE		= 6,
	CSS_COMPUTED_CONTENT_CLOSE_QUOTE	= 7,
	CSS_COMPUTED_CONTENT_NO_OPEN_QUOTE	= 8,
	CSS_COMPUTED_CONTENT_NO_CLOSE_QUOTE	= 9
};

typedef struct css_computed_content_item {
	uint8_t type;
	union {
		lwc_string *string;
		lwc_string *uri;
		lwc_string *attr;
		struct {
			lwc_string *name;
			uint8_t style;
		} counter;
		struct {
			lwc_string *name;
			lwc_string *sep;
			uint8_t style;
		} counters;
	} data;
} css_computed_content_item;

typedef struct css_computed_box_shadow_item {
	uint8_t type;
	css_fixed offset_x;
	css_unit offset_x_unit;
	css_fixed offset_y;
	css_unit offset_y_unit;
	css_fixed blur;
	css_unit blur_unit;
	css_fixed spread;
	css_unit spread_unit;
	css_color color;
} css_computed_box_shadow_item;

typedef struct css_computed_corner_radius {
	css_fixed x;
	css_fixed y;
	css_unit x_unit;
	css_unit y_unit;
} css_computed_corner_radius;

typedef struct css_computed_border_radii {
	css_computed_corner_radius corners[4];
} css_computed_border_radii;

typedef struct css_computed_text_shadow_item {
	uint8_t type;
	css_fixed offset_x, offset_y, blur;
	css_unit offset_x_unit, offset_y_unit, blur_unit;
	css_color color;
} css_computed_text_shadow_item;

typedef struct css_computed_text_shadow_list {
	uint32_t count;
	css_computed_text_shadow_item items[];
} css_computed_text_shadow_list;

typedef struct css_computed_border_image_value {
	uint8_t type;
	css_fixed value;
	css_unit unit;
} css_computed_border_image_value;

typedef struct css_computed_border_image_slice_data {
	bool fill;
	css_computed_border_image_value values[4];
} css_computed_border_image_slice_data;

typedef struct css_computed_border_image_width_data {
	css_computed_border_image_value values[4];
} css_computed_border_image_width_data;

typedef struct css_computed_border_image_outset_data {
	css_computed_border_image_value values[4];
} css_computed_border_image_outset_data;

typedef struct css_computed_custom_property_item {
	lwc_string *name;
	lwc_string *value;
	uint32_t specificity;
	uint8_t origin;
	uint8_t important;
} css_computed_custom_property_item;

typedef struct css_computed_var_ref_item {
	lwc_string *property_name;
	lwc_string *value;
	uint16_t property_index;
	uint32_t specificity;
	uint8_t important;
	uint8_t origin;
} css_computed_var_ref_item;

typedef struct css_computed_prop_specificity {
	uint16_t property_index;  /* CSS_PROP_* longhand (< CSS_N_PROPERTIES) */
	uint8_t  origin;
	uint32_t specificity;
} css_computed_prop_specificity;

css_error css_computed_style_destroy(css_computed_style *style);

css_error css_computed_style_compose(
		const css_computed_style *restrict parent,
		const css_computed_style *restrict child,
		css_error (*compute_font_size)(void *pw,
				const struct css_hint *parent,
				struct css_hint *size),
		void *pw,
		css_computed_style **restrict result);

/******************************************************************************
 * Property accessors below here                                              *
 ******************************************************************************/

uint8_t css_computed_letter_spacing(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_outline_color(
		const css_computed_style *style, css_color *color);

uint8_t css_computed_outline_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_border_spacing(
		const css_computed_style *style,
		css_fixed *hlength, css_unit *hunit,
		css_fixed *vlength, css_unit *vunit);

uint8_t css_computed_word_spacing(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_counter_increment(
		const css_computed_style *style,
		const css_computed_counter **counters);

uint8_t css_computed_counter_reset(
		const css_computed_style *style,
		const css_computed_counter **counters);

uint8_t css_computed_cursor(
		const css_computed_style *style,
		lwc_string ***urls);

uint8_t css_computed_clip(
		const css_computed_style *style,
		css_computed_clip_rect *rect);

uint8_t css_computed_content(
		const css_computed_style *style,
		const css_computed_content_item **content);

uint8_t css_computed_vertical_align(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_font_size(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_border_top_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_border_right_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_border_bottom_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_border_left_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_background_image(
		const css_computed_style *style,
		lwc_string **url);

uint8_t css_computed_background_clip(
		const css_computed_style *style);

uint8_t css_computed_background_origin(
		const css_computed_style *style);

uint8_t css_computed_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_list_style_image(
		const css_computed_style *style,
		lwc_string **url);

uint8_t css_computed_quotes(
		const css_computed_style *style,
		lwc_string ***quotes);

uint8_t css_computed_top(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_right(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_bottom(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_left(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_border_top_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_border_right_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_border_bottom_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_border_left_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_box_sizing(
		const css_computed_style *style);

uint8_t css_computed_aspect_ratio(
		const css_computed_style *style,
		css_fixed *numerator, css_fixed *denominator);

uint8_t css_computed_height(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_line_height(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_background_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_z_index(
		const css_computed_style *style,
		int32_t *z_index);

uint8_t css_computed_margin_top(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_margin_right(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_margin_bottom(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_margin_left(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_background_attachment(
		const css_computed_style *style);

uint8_t css_computed_border_image_source(
		const css_computed_style *style,
		lwc_string **url);

uint8_t css_computed_border_image_repeat(
		const css_computed_style *style,
		uint8_t *horizontal, uint8_t *vertical);

uint8_t css_computed_border_image_slice(
		const css_computed_style *style,
		css_computed_border_image_slice_data *slice);

uint8_t css_computed_border_image_width(
		const css_computed_style *style,
		css_computed_border_image_width_data *width);

uint8_t css_computed_border_image_outset(
		const css_computed_style *style,
		css_computed_border_image_outset_data *outset);

uint8_t css_computed_border_collapse(
		const css_computed_style *style);

uint8_t css_computed_caption_side(
		const css_computed_style *style);

uint8_t css_computed_direction(
		const css_computed_style *style);

uint8_t css_computed_max_height(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_max_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_empty_cells(
		const css_computed_style *style);

uint8_t css_computed_float(
		const css_computed_style *style);

uint8_t css_computed_writing_mode(
		const css_computed_style *style);

uint8_t css_computed_font_style(
		const css_computed_style *style);

uint8_t css_computed_min_height(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_min_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_background_repeat(
		const css_computed_style *style);

uint8_t css_computed_clear(
		const css_computed_style *style);

uint8_t css_computed_padding_top(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_padding_right(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_padding_bottom(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_padding_left(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_overflow_x(
		const css_computed_style *style);

uint8_t css_computed_overflow_y(
		const css_computed_style *style);

uint8_t css_computed_position(
		const css_computed_style *style);

uint8_t css_computed_opacity(
		const css_computed_style *style,
		css_fixed *opacity);

uint8_t css_computed_text_transform(
		const css_computed_style *style);

uint8_t css_computed_text_indent(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_text_overflow(
		const css_computed_style *style,
		lwc_string **string);

uint8_t css_computed_white_space(
		const css_computed_style *style);

uint8_t css_computed_background_position(
		const css_computed_style *style,
		css_fixed *hlength, css_unit *hunit,
		css_fixed *vlength, css_unit *vunit);

uint8_t css_computed_break_after(
		const css_computed_style *style);

uint8_t css_computed_break_before(
		const css_computed_style *style);

uint8_t css_computed_break_inside(
		const css_computed_style *style);

uint8_t css_computed_column_count(
		const css_computed_style *style,
		int32_t *column_count);

uint8_t css_computed_column_fill(
		const css_computed_style *style);

uint8_t css_computed_column_gap(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_row_gap(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_column_rule_color(
		const css_computed_style *style,
		css_color *color);

uint8_t css_computed_column_rule_style(
		const css_computed_style *style);

uint8_t css_computed_column_rule_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_column_span(
		const css_computed_style *style);

uint8_t css_computed_column_width(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_display(
		const css_computed_style *style, bool root);

uint8_t css_computed_display_static(
		const css_computed_style *style);

uint8_t css_computed_font_variant(
		const css_computed_style *style);

uint8_t css_computed_text_decoration(
		const css_computed_style *style);

uint8_t css_computed_font_family(
		const css_computed_style *style,
		lwc_string ***names);

uint8_t css_computed_border_top_style(
		const css_computed_style *style);

uint8_t css_computed_border_right_style(
		const css_computed_style *style);

uint8_t css_computed_border_bottom_style(
		const css_computed_style *style);

uint8_t css_computed_border_left_style(
		const css_computed_style *style);

uint8_t css_computed_font_weight(
		const css_computed_style *style);

uint8_t css_computed_list_style_type(
		const css_computed_style *style);

uint8_t css_computed_outline_style(
		const css_computed_style *style);

uint8_t css_computed_table_layout(
		const css_computed_style *style);

uint8_t css_computed_unicode_bidi(
		const css_computed_style *style);

uint8_t css_computed_visibility(
		const css_computed_style *style);

uint8_t css_computed_list_style_position(
		const css_computed_style *style);

uint8_t css_computed_text_align(
		const css_computed_style *style);

uint8_t css_computed_page_break_after(
		const css_computed_style *style);

uint8_t css_computed_page_break_before(
		const css_computed_style *style);

uint8_t css_computed_page_break_inside(
		const css_computed_style *style);

uint8_t css_computed_orphans(
		const css_computed_style *style,
		int32_t *orphans);

uint8_t css_computed_widows(
		const css_computed_style *style,
		int32_t *widows);

uint8_t css_computed_align_content(
		const css_computed_style *style);

uint8_t css_computed_align_items(
		const css_computed_style *style);

uint8_t css_computed_align_self(
		const css_computed_style *style);

uint8_t css_computed_flex_basis(
		const css_computed_style *style,
		css_fixed *length,
		css_unit *unit);

uint8_t css_computed_flex_direction(
		const css_computed_style *style);

uint8_t css_computed_flex_grow(
		const css_computed_style *style,
		css_fixed *number);

uint8_t css_computed_flex_shrink(
		const css_computed_style *style,
		css_fixed *number);

uint8_t css_computed_flex_wrap(
		const css_computed_style *style);

uint8_t css_computed_justify_content(
		const css_computed_style *style);

uint8_t css_computed_order(
		const css_computed_style *style,
		int32_t *order);

uint8_t css_computed_grid_column_start(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_grid_column_end(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_grid_row_start(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_grid_row_end(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

/**
 * Return a copy of the computed grid column track list.
 *
 * For a positive count the caller owns and must free both returned arrays.
 * A SET result always has a positive count. On allocation failure the stored
 * type may still be returned, but the arrays are NULL and count is zero.
 */
uint8_t css_computed_grid_template_columns(
		const css_computed_style *style,
        int32_t* n_values,
		css_fixed** values, css_unit** units);

/**
 * Return a copy of the computed grid row track list.
 *
 * For a positive count the caller owns and must free both returned arrays.
 * A SET result always has a positive count. On allocation failure the stored
 * type may still be returned, but the arrays are NULL and count is zero.
 */
uint8_t css_computed_grid_template_rows(
		const css_computed_style *style,
        int32_t* n_values,
		css_fixed** values, css_unit** units);

uint8_t css_computed_grid_template_areas(
		const css_computed_style *style,
		lwc_string ***rows);

uint8_t css_computed_grid_auto_flow(
		const css_computed_style *style);

uint8_t css_computed_grid_auto_rows(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_grid_auto_columns(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit);

uint8_t css_computed_grid_area(
		const css_computed_style *style,
		lwc_string **name);
uint8_t css_computed_border_top_left_radius(
        const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit);

uint8_t css_computed_border_top_right_radius(
        const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit);

uint8_t css_computed_border_bottom_left_radius(
        const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit);

uint8_t css_computed_border_bottom_right_radius(
        const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit);

uint8_t css_computed_text_align_last(
        const css_computed_style *style);

uint8_t css_computed_text_justify(
        const css_computed_style *style,
        css_fixed *length, css_unit *unit);

const css_computed_text_shadow_list *css_computed_text_shadows(
        const css_computed_style *style);

uint8_t css_computed_box_shadow(
        const css_computed_style *style,
        css_fixed* box_shadow_offset_x, css_unit* box_shadow_offset_x_unit,
        css_fixed* box_shadow_offset_y, css_unit* box_shadow_offset_y_unit,
        css_fixed* box_shadow_blur, css_unit* box_shadow_blur_unit,
        css_fixed* box_shadow_spread, css_unit* box_shadow_spread_unit,
        css_color* box_shadow_color);

uint32_t css_computed_box_shadow_count(const css_computed_style *style);

uint8_t css_computed_box_shadow_layer(
		const css_computed_style *style,
		uint32_t index,
		css_fixed* box_shadow_offset_x, css_unit* box_shadow_offset_x_unit,
		css_fixed* box_shadow_offset_y, css_unit* box_shadow_offset_y_unit,
		css_fixed* box_shadow_blur, css_unit* box_shadow_blur_unit,
		css_fixed* box_shadow_spread, css_unit* box_shadow_spread_unit,
		css_color* box_shadow_color);

/**
 * Query the inset flag of a specific box-shadow layer.
 *
 * \param style  The computed style
 * \param index  Zero-based layer index
 * \return true if the layer is an inset shadow, false otherwise.
 *         Also returns false when the index is out of range or
 *         there is no box shadow set.
 */
bool css_computed_box_shadow_layer_is_inset(
		const css_computed_style *style,
		uint32_t index);

/* CSS Custom Properties (CSS Variables) */

/**
 * Look up a CSS custom property (variable) by name.
 *
 * \param style     The computed style
 * \param var_name  The variable name, e.g. "--my-color" (NUL-terminated)
 * \param out_value On success, set to the raw value string (pointer is
 *                  valid as long as the style is alive), or NULL when
 *                  the property is not found.
 * \return CSS_OK on success, CSS_BADPARM on bad parameters.
 */
css_error css_computed_custom_property(
        const css_computed_style *style,
        const char *var_name,
        const char **out_value);

/**
 * Return the number of custom properties in the computed style.
 *
 * \param style  The computed style
 * \return number of custom properties, or 0 on error / none.
 */
uint32_t css_computed_custom_property_count(
        const css_computed_style *style);

/**
 * Enumerate custom properties by index.
 *
 * \param style      The computed style
 * \param index      Zero-based index (0 .. count-1)
 * \param out_name   On success, set to the property name string
 *                   (e.g. "--my-color"), valid while style is alive.
 * \param out_value  On success, set to the raw value string,
 *                   valid while style is alive.
 * \return CSS_OK on success, CSS_BADPARM on bad parameters / out-of-range index.
 */
css_error css_computed_custom_property_by_index(
        const css_computed_style *style,
        uint32_t index,
        const char **out_name,
        const char **out_value);

/**
 * Resolve a var() expression against the computed style's custom properties.
 *
 * \param style     The computed style
 * \param expr      The var() expression, e.g. "var(--my-color)" or
 *                  "var(--my-color, fallback)"
 * \param out_value On success, set to a newly allocated NUL-terminated string
 *                  containing the resolved value (caller must free()), or
 *                  set to NULL when the variable is not found and no fallback
 *                  is provided.
 * \return CSS_OK on success, CSS_BADPARM on bad parameters.
 */
css_error css_computed_custom_property_resolve(
        const css_computed_style *style,
        const char *expr,
        char **out_value);

/**
 * Release thread-local resources used by var() parsing for the current thread.
 *
 * This is intended to be called when a worker thread is about to exit or when
 * the embedding application wants to release cached parser state explicitly.
 *
 * \return CSS_OK on success.
 */
css_error css_computed_var_parser_cleanup(void);

/**
 * Return the number of var() references in the computed style.
 *
 * \param style  The computed style
 * \return number of var_refs, or 0 on error / none.
 */
uint32_t css_computed_var_ref_count(
        const css_computed_style *style);

/**
 * Enumerate var() references by index.
 *
 * \param style       The computed style
 * \param index       Zero-based index (0 .. count-1)
 * \param out_property_name On success, set to the CSS property name string
 * \param out_value         On success, set to the var() expression string,
 *                          valid while style is alive.
 * \return CSS_OK on success, CSS_BADPARM on bad parameters / out-of-range index.
 */
css_error css_computed_var_ref_by_index(
        const css_computed_style *style,
        uint32_t index,
        const char **out_property_name,
        const char **out_value);

/**
 * Look up a var() reference by property opcode.
 *
 * \param style      The computed style
 * \param property_name  The CSS property name to search for
 * \param out_value      On success, set to the var() expression string,
 *                       or NULL if no var_ref exists for this property.
 * \return CSS_OK on success, CSS_BADPARM on bad parameters.
 */
css_error css_computed_var_ref_by_property(
        const css_computed_style *style,
        const char *property_name,
        const char **out_value);

uint8_t css_computed_word_break(
        const css_computed_style *style);

uint8_t css_computed_line_break(
        const css_computed_style *style);

uint8_t css_computed_word_wrap(
        const css_computed_style *style);

uint8_t css_computed_baseline_shift(
        const css_computed_style *style);

uint8_t css_computed_clip_path(const css_computed_style *style,
        lwc_string **string);

uint8_t css_computed_clip_rule(
        const css_computed_style *style);

uint8_t css_computed_comp_op(
        const css_computed_style *style);

uint8_t css_computed_enable_background(
        const css_computed_style *style);

uint8_t css_computed_fill(
        const css_computed_style *style,
        lwc_string **string, css_color* color);

uint8_t css_computed_fill_opacity(
        const css_computed_style *style,
        css_fixed *length);

uint8_t css_computed_fill_rule(
        const css_computed_style *style);

/**
 * Return the computed filter function list owned by style.
 *
 * The returned list is read-only and remains valid only while style remains
 * alive and unchanged. On a fully composed style, NULL represents `none`.
 * Use css_computed_filter_type() when inspecting an intermediate cascade
 * style where an unresolved `inherit` must be distinguished from `none`.
 * Scalar functions store unitless numbers unchanged with CSS_UNIT_NUMBER.
 * Percentages retain their CSS numeric
 * value, so 80% is stored as FIX(80) and consumers divide by 100. A value
 * with CSS_UNIT_CALC instead contains an index for
 * css_computed_style_get_calc(style, index).
 * Calc expressions are evaluated at used-value time; consumers must then
 * clamp scalar filter results to the function's documented range.
 * Omitted blur() and hue-rotate() arguments default to zero; other scalar
 * filter function arguments default to the unitless number one.
 * Drop-shadow length fields follow the same rule. Its omitted color defaults
 * to currentColor; when color_is_current_color is true, ignore color and use
 * the computed current color at used-value time.
 */
const css_computed_filter_list *css_computed_filters(
        const css_computed_style *style);
/** Return CSS_FILTER_INHERIT when style is NULL. */
uint8_t css_computed_filter_type(const css_computed_style *style);

uint8_t css_computed_flood_color(
        const css_computed_style *style,
        css_color *color);

uint8_t css_computed_flood_opacity(
        const css_computed_style *style,
        css_fixed *length);

uint8_t css_computed_font_stretch(
        const css_computed_style *style);

uint8_t css_computed_marker_start(
        const css_computed_style *style,
        lwc_string **string);

uint8_t css_computed_marker_mid(
        const css_computed_style *style,
        lwc_string **string);

uint8_t css_computed_marker_end(
        const css_computed_style *style,
        lwc_string **string);

uint8_t css_computed_mask(
        const css_computed_style *style,
        lwc_string **string);

uint8_t css_computed_shape_rendering(
        const css_computed_style *style);

uint8_t css_computed_stop_color(
        const css_computed_style *style,
        css_color *color);

uint8_t css_computed_stop_opacity(
        const css_computed_style *style,
        css_fixed *length);

uint8_t css_computed_stroke(
        const css_computed_style *style,
        lwc_string **string, css_color* color);

uint8_t css_computed_stroke_width(
        const css_computed_style *style,
        css_fixed *length, css_unit *unit);

uint8_t css_computed_stroke_opacity(
        const css_computed_style *style,
        css_fixed *length);

/**
 * Return a copy of the computed stroke dash array.
 *
 * When the returned size is positive, the caller owns both arrays written to
 * values and units and must free them. Empty or allocation-failure results
 * set both pointers to NULL and the size to zero.
 */
uint8_t css_computed_stroke_dasharray(
		const css_computed_style *style,
        int32_t* n_values,
		css_fixed** values, css_unit** units);

uint8_t css_computed_stroke_dashoffset(
        const css_computed_style *style,
        css_fixed *length, css_unit *unit);

uint8_t css_computed_stroke_linecap(
        const css_computed_style *style);

uint8_t css_computed_stroke_linejoin(
        const css_computed_style *style);

uint8_t css_computed_stroke_miterlimit(
        const css_computed_style *style,
        css_fixed *length);

uint8_t css_computed_text_anchor(
        const css_computed_style *style);

uint8_t css_computed_text_rendering(const css_computed_style *style);

uint8_t css_computed_transform(const css_computed_style *style,
        const css_transform_function **items, uint32_t *count);
uint8_t css_computed_transform_origin(const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit);

uint8_t css_computed_appearance(const css_computed_style *style);

bool css_computed_style_is_equal(struct css_computed_style *a,
        struct css_computed_style *b);

uint8_t css_computed_foil_color_info(
        const css_computed_style *style, css_color *color);

uint8_t css_computed_foil_color_warning(
        const css_computed_style *style, css_color *color);

uint8_t css_computed_foil_color_danger(
        const css_computed_style *style, css_color *color);

uint8_t css_computed_foil_color_success(
        const css_computed_style *style, css_color *color);

uint8_t css_computed_foil_color_primary(
        const css_computed_style *style, css_color *color);

uint8_t css_computed_foil_color_secondary(
        const css_computed_style *style, css_color *color);

uint8_t css_computed_foil_candidate_marks(
        const css_computed_style *style, lwc_string **marks);

uint8_t css_computed_background_size(
        const css_computed_style *style,
        css_fixed *hlength, css_unit *hunit,
        css_fixed *vlength, css_unit *vunit);

css_calc_node *css_computed_style_get_calc(
        const css_computed_style *style, uint32_t calc_index);

/**
 * Get the number of background gradient layers in the computed style.
 *
 * \param style  The computed style
 * \return Number of gradient layers (0 if none or style is NULL)
 */
uint32_t css_computed_background_gradient_count(
        const css_computed_style *style);

/**
 * Get a background gradient layer by index.
 *
 * If gradient stop positions contain calc() expressions, the stop's unit
 * field is CSS_UNIT_CALC and the position field holds a calc_index.
 * Use css_computed_style_get_calc() to retrieve the expression tree,
 * then css__calc_evaluate() to compute the final value.
 *
 * For var() references in gradient values, they are resolved during the
 * compose phase (css_computed_style_compose) before being stored in the
 * computed style, so this API always returns resolved gradients.
 *
 * \param style  The computed style
 * \param index  Zero-based layer index
 * \return Pointer to the gradient struct (valid as long as the style is
 *         alive), or NULL if index out of range or no gradients are set.
 */
const css_gradient *css_computed_background_gradient(
        const css_computed_style *style,
        uint32_t index);

#ifdef __cplusplus
}
#endif

#endif

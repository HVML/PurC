/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 * Copyright (C) 2021 Beijing FMSoft Technologies Co., Ltd.
 */

#ifndef css_css__parse_properties_properties_h_
#define css_css__parse_properties_properties_h_

#include "select/stylesheet.h"
#include "lex/lex.h"
#include "parse/language.h"
#include "parse/propstrings.h"

/**
 * Type of property handler function
 */
typedef css_error (*css_prop_handler)(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

extern const css_prop_handler property_handlers[LAST_PROP + 1 - FIRST_PROP];

css_error css__parse_align_content(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_align_items(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_align_self(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_aspect_ratio(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_aspect_ratio_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int op);
css_error css__parse_azimuth(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_attachment(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_clip(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_image(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_image_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int op);
css_error css__parse_background_origin(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_position(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_background_repeat(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_bottom(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_bottom_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_bottom_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_bottom_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_image(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_image_source(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_image_slice(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_image_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_image_outset(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_image_repeat(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_radius(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_collapse(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_left(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_left_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_left_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_left_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_right(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_right_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_right_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_right_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_spacing(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_top(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_top_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_top_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_top_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_border_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_bottom(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_box_sizing(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_break_after(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_break_before(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_break_inside(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_caption_side(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_clear(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_clip(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_columns(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_count(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_fill(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_gap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_rule_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_rule_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_rule_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_span(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_column_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_content(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_counter_increment(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_counter_reset(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_cue(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_cue_after(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_cue_before(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_cursor(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_direction(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_display(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_elevation(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_empty_cells(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex_basis(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex_direction(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex_flow(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex_grow(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex_shrink(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_flex_wrap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_float(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_font(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_font_family(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_font_size(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_font_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_font_variant(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_font_weight(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_height(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_justify_content(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_left(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_letter_spacing(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_line_height(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_list_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_list_style_image(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_list_style_position(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_list_style_type(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_margin(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_margin_bottom(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_margin_left(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_margin_right(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_margin_top(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_max_height(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_max_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_min_height(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_min_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_opacity(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_order(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_orphans(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_outline(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_outline_color(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_outline_style(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_outline_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_overflow(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_overflow_x(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_overflow_y(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_padding(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_padding_bottom(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_padding_left(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_padding_right(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_padding_top(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_page_break_after(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_page_break_before(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_page_break_inside(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_pause(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_pause_after(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_pause_before(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_pitch_range(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_pitch(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_play_during(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_position(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_quotes(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_richness(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_right(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_speak_header(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_speak_numeral(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_speak_punctuation(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_speak(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_speech_rate(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_stress(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_table_layout(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_text_align(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_text_decoration(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_text_indent(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_text_transform(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_top(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_unicode_bidi(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_vertical_align(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_visibility(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_voice_family(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_volume(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_white_space(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_widows(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_width(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_word_spacing(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_writing_mode(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

/* CSS3: Box Shadow */
css_error css__parse_box_shadow_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_box_shadow(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);

/* CSS3: Custom Properties */

/* CSS3: Custom Properties */
css_error css__parse_custom_property(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_var_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

/* CSS3: Calc */
css_error css__parse_calc_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_calc_node **expr_out);

/* Legacy wrapper */
css_error css__parse_calc_function_legacy(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

/* CSS3: Gradients */
css_error css__parse_gradient_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
void css__gradient_destroy_wrapper(css_gradient *grad);

/* CSS3: Animation */
css_error css__parse_animation_name(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_animation_duration(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_animation_timing_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_animation_shorthand(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_keyframes_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result);

/* CSS3: Transition */
css_error css__parse_transition_property(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_transition_duration(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_transition_timing_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_transition_delay(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_transition_shorthand(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

/* CSS3: @supports */
css_error css__parse_supports_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result);

/* CSS3: @layer */
css_error css__parse_layer_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result);

/* CSS3: @container */
css_error css__parse_container_rule(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_rule **result);

/* CSS3: Color */
css_error css__parse_color_value(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, uint32_t *color_out);

// grid begin
css_error css__parse_grid_template_columns(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_grid_template_columns_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int np);
css_error css__parse_grid_template_rows(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_grid_template_rows_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int np);
css_error css__parse_grid_column_start(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_grid_column_end(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_grid_row_start(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_grid_row_end(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_border_top_left_radius(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_border_top_left_radius_impl(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *result, int np);
css_error css__parse_border_top_right_radius(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_border_top_right_radius_impl(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *result, int np);
css_error css__parse_border_bottom_left_radius(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_border_bottom_left_radius_impl(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *result, int np);
css_error css__parse_border_bottom_right_radius(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_border_bottom_right_radius_impl(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *result, int np);
css_error css__parse_text_align_last(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_text_justify(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_text_overflow(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_text_overflow_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_text_shadow(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_text_shadow_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_word_break(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_word_wrap(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_baseline_shift(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_clip_path(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_clip_path_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_clip_rule(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_comp_op(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_enable_background(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_fill(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_fill_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_fill_opacity(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_fill_opacity_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_fill_rule(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_filter(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_filter_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_flood_color(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_flood_opacity(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_flood_opacity_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_font_stretch(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_marker_start(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_marker_mid(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_marker_end(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_mask(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_shape_rendering(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stop_color(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stop_opacity(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stop_opacity_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_stroke(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_stroke_width(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_opacity(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_opacity_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_stroke_dasharray(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_dasharray_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_stroke_dashoffset(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_linecap(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_linejoin(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_stroke_miterlimit(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_text_anchor(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_text_rendering(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_transform(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse_transform_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
css_error css__parse_transform_origin(css_language *c,
        const parserutils_vector *vector, int *ctx, css_style *result);
css_error css__parse_transform_origin_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);
        
css_error css__parse_appearance(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_color_info(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_color_warning(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_color_danger(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_color_success(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_color_primary(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_color_secondary(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);
css_error css__parse__foil_candidate_marks(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);

css_error css__parse__foil_candidate_marks_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);

css_error css__parse_background_size(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result);

css_error css__parse_background_size_impl(css_language *c,
        const parserutils_vector *vector, int *ctx,
        css_style *result, int np);

css_error css__parse_row_gap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_gap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_inset(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid_gap(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid_template_areas(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid_auto_flow(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid_auto_flow_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int np);

css_error css__parse_grid_auto_rows(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid_auto_columns(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_grid_area(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_box_shadow(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);

css_error css__parse_z_index(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result);
css_error css__parse_box_shadow_impl(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result, int np);

#endif

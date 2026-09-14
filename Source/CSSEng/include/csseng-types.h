/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright 2007 John-Mark Bell <jmb@netsurf-browser.org>
 */

#ifndef libcss_types_h_
#define libcss_types_h_

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "csseng-wapcaplet.h"
#include "csseng-fpmath.h"
#include "csseng-errors.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * Source of charset information, in order of importance.
 * A client-dictated charset will override all others.
 * A document-specified charset will override autodetection or the default.
 */
typedef enum css_charset_source {
	CSS_CHARSET_DEFAULT          = 0,	/**< Default setting */
	CSS_CHARSET_REFERRED         = 1,	/**< From referring document */
	CSS_CHARSET_METADATA         = 2,	/**< From linking metadata */
	CSS_CHARSET_DOCUMENT         = 3,	/**< Defined in document */
	CSS_CHARSET_DICTATED         = 4	/**< Dictated by client */
} css_charset_source;

/**
 * Stylesheet language level -- defines parsing rules and supported properties
 */
typedef enum css_language_level {
	CSS_LEVEL_1                 = 0,	/**< CSS 1 */
	CSS_LEVEL_2                 = 1,	/**< CSS 2 */
	CSS_LEVEL_21                = 2,	/**< CSS 2.1 */
	CSS_LEVEL_3                 = 3,	/**< CSS 3 */
	CSS_LEVEL_DEFAULT           = CSS_LEVEL_21	/**< Default level */
} css_language_level;

/**
 * Stylesheet media types
 */
typedef enum css_media_type {
	CSS_MEDIA_AURAL             = (1 << 0),
	CSS_MEDIA_BRAILLE           = (1 << 1),
	CSS_MEDIA_EMBOSSED          = (1 << 2),
	CSS_MEDIA_HANDHELD          = (1 << 3),
	CSS_MEDIA_PRINT             = (1 << 4),
	CSS_MEDIA_PROJECTION        = (1 << 5),
	CSS_MEDIA_SCREEN            = (1 << 6),
	CSS_MEDIA_SPEECH            = (1 << 7),
	CSS_MEDIA_TTY               = (1 << 8),
	CSS_MEDIA_TV                = (1 << 9),
	CSS_MEDIA_ALL               = CSS_MEDIA_AURAL | CSS_MEDIA_BRAILLE |
	                              CSS_MEDIA_EMBOSSED | CSS_MEDIA_HANDHELD |
	                              CSS_MEDIA_PRINT | CSS_MEDIA_PROJECTION |
	                              CSS_MEDIA_SCREEN | CSS_MEDIA_SPEECH |
	                              CSS_MEDIA_TTY | CSS_MEDIA_TV
} css_media_type;

/**
 * Stylesheet origin
 */
typedef enum css_origin {
	CSS_ORIGIN_UA               = 0,	/**< User agent stylesheet */
	CSS_ORIGIN_USER             = 1,	/**< User stylesheet */
	CSS_ORIGIN_AUTHOR           = 2		/**< Author stylesheet */
} css_origin;

/** CSS colour -- AARRGGBB */
typedef uint32_t css_color;

/* CSS unit */
typedef enum css_unit {
	CSS_UNIT_PX                 = 0x00,
	CSS_UNIT_EX                 = 0x01,
	CSS_UNIT_EM                 = 0x02,
	CSS_UNIT_IN                 = 0x03,
	CSS_UNIT_CM                 = 0x04,
	CSS_UNIT_MM                 = 0x05,
	CSS_UNIT_PT                 = 0x06,
	CSS_UNIT_PC                 = 0x07,
	CSS_UNIT_CAP                = 0x08,
	CSS_UNIT_CH                 = 0x09,
	CSS_UNIT_IC                 = 0x0a,
	CSS_UNIT_REM                = 0x0b,
	CSS_UNIT_LH                 = 0x0c,
	CSS_UNIT_RLH                = 0x0d,
	CSS_UNIT_VH                 = 0x0e,
	CSS_UNIT_VW                 = 0x0f,
	CSS_UNIT_VI                 = 0x10,
	CSS_UNIT_VB                 = 0x11,
	CSS_UNIT_VMIN               = 0x12,
	CSS_UNIT_VMAX               = 0x13,
	CSS_UNIT_Q                  = 0x14,

	CSS_UNIT_PCT                = 0x15,	/* Percentage */

	CSS_UNIT_DEG                = 0x16,
	CSS_UNIT_GRAD               = 0x17,
	CSS_UNIT_RAD                = 0x18,
	CSS_UNIT_TURN               = 0x22,

	CSS_UNIT_MS                 = 0x19,
	CSS_UNIT_S                  = 0x1a,

	CSS_UNIT_HZ                 = 0x1b,
	CSS_UNIT_KHZ                = 0x1c,

	CSS_UNIT_DPI                = 0x1d,
	CSS_UNIT_DPCM               = 0x1e,
	CSS_UNIT_DPPX               = 0x1f,
	CSS_UNIT_FR                 = 0x20,
	CSS_UNIT_CALC               = 0x21, /* calc() / min() / max() / clamp() */
	CSS_UNIT_NUMBER             = 0x23, /* Unitless scalar number */
} css_unit;

typedef struct css_media_ratio {
	css_fixed width;
	css_fixed height;
} css_media_ratio;

/**
 * Media orienations
 */
typedef enum css_media_orientation {
	CSS_MEDIA_ORIENTATION_PORTRAIT  = 0,
	CSS_MEDIA_ORIENTATION_LANDSCAPE = 1
} css_media_orientation;

/**
 * Media scans
 */
typedef enum css_media_scan {
	CSS_MEDIA_SCAN_PROGRESSIVE = 0,
	CSS_MEDIA_SCAN_INTERLACE   = 1
} css_media_scan;

/**
 * Media update-frequencies
 */
typedef enum css_media_update_frequency {
	CSS_MEDIA_UPDATE_FREQUENCY_NORMAL = 0,
	CSS_MEDIA_UPDATE_FREQUENCY_SLOW   = 1,
	CSS_MEDIA_UPDATE_FREQUENCY_NONE   = 2
} css_media_update_frequency;

/**
 * Media block overflows
 */
typedef enum css_media_overflow_block {
	CSS_MEDIA_OVERFLOW_BLOCK_NONE           = 0,
	CSS_MEDIA_OVERFLOW_BLOCK_SCROLL         = 1,
	CSS_MEDIA_OVERFLOW_BLOCK_OPTIONAL_PAGED = 2,
	CSS_MEDIA_OVERFLOW_BLOCK_PAGED          = 3
} css_media_overflow_block;

/**
 * Media inline overflows
 */
typedef enum css_media_overflow_inline {
	CSS_MEDIA_OVERFLOW_INLINE_NONE   = 0,
	CSS_MEDIA_OVERFLOW_INLINE_SCROLL = 1
} css_media_overflow_inline;

/**
 * Media pointers
 */
typedef enum css_media_pointer {
	CSS_MEDIA_POINTER_NONE   = 0,
	CSS_MEDIA_POINTER_COARSE = 1,
	CSS_MEDIA_POINTER_FINE   = 2
} css_media_pointer;

/**
 * Media hovers
 */
typedef enum css_media_hover {
	CSS_MEDIA_HOVER_NONE      = 0,
	CSS_MEDIA_HOVER_ON_DEMAND = 1,
	CSS_MEDIA_HOVER_HOVER     = 2
} css_media_hover;

/**
 * Media light-levels
 */
typedef enum css_media_light_level {
	CSS_MEDIA_LIGHT_LEVEL_NORMAL = 0,
	CSS_MEDIA_LIGHT_LEVEL_DIM    = 1,
	CSS_MEDIA_LIGHT_LEVEL_WASHED = 2
} css_media_light_level;

/**
 * Media scriptings
 */
typedef enum css_media_scripting {
	CSS_MEDIA_SCRIPTING_NONE         = 0,
	CSS_MEDIA_SCRIPTING_INITIAL_ONLY = 1,
	CSS_MEDIA_SCRIPTING_ENABLED      = 2
} css_media_scripting;

typedef struct css_media_resolution {
	css_fixed value;
	css_unit unit;
} css_media_resolution;

/**
 * Media specification
 */
typedef struct css_media {
	/* Media type */
	css_media_type        type;

	/* Viewport / page media features */
	css_fixed             width;  /* In css pixels */
	css_fixed             height; /* In css pixels */
	css_media_ratio       aspect_ratio;
	css_media_orientation orientation;

	/* Display quality media features */
	css_media_resolution       resolution;
	css_media_scan             scan;
	css_fixed                  grid; /** boolean: {0|1} */
	css_media_update_frequency update;
	css_media_overflow_block   overflow_block;
	css_media_overflow_inline  overflow_inline;

	/* Color media features */
	css_fixed color;      /* colour bpp (0 for monochrome) */
	css_fixed color_index;
	css_fixed monochrome; /* monochrome bpp (0 for colour) */
	css_fixed inverted_colors; /** boolean: {0|1} */

	/* Interaction media features */
	css_media_pointer pointer;
	css_media_pointer any_pointer;
	css_media_hover   hover;
	css_media_hover   any_hover;

	/* Environmental media features */
	css_media_light_level light_level;

	/* Scripting media features */
	css_media_scripting scripting;

	/* Client details for length conversion */
	css_fixed client_font_size;   /* In pt */
	css_fixed client_line_height; /* In css pixels */
} css_media;

/**
 * Type of a qualified name
 */
typedef struct css_qname {
	/**
	 * Namespace URI:
	 *
	 * NULL for no namespace
	 * '*' for any namespace (including none)
	 * URI for a specific namespace
	 */
	lwc_string *ns;

	/**
	 * Local part of qualified name
	 */
	lwc_string *name;
} css_qname;

typedef struct css_stylesheet css_stylesheet;

typedef struct css_select_ctx css_select_ctx;

typedef struct css_element_selector css_element_selector;

/* CSS3: Custom Properties (CSS Variables) */
typedef struct css_custom_property {
	void *name;            /* lwc_string* - variable name (without -- prefix) */
	void *value;           /* css_token* - Token sequence */
	bool inherited;
} css_custom_property;

typedef struct css_custom_property_map {
	css_custom_property *props;
	uint32_t count;
	uint32_t capacity;
} css_custom_property_map;

/* CSS3: Calc Expression Tree */
typedef enum {
	CSS_CALC_NODE_NUMBER,
	CSS_CALC_NODE_DIMENSION,
	CSS_CALC_NODE_PERCENTAGE,
	CSS_CALC_NODE_OPERATOR,
	CSS_CALC_NODE_FUNCTION,
	CSS_CALC_NODE_VAR
} css_calc_node_type;

/* CSS3: Calc Function Types for min/max/clamp */
enum css_calc_function_e {
	CSS_CALC_FUNC_CALC  = 0,
	CSS_CALC_FUNC_MIN   = 1,
	CSS_CALC_FUNC_MAX   = 2,
	CSS_CALC_FUNC_CLAMP = 3
};

typedef struct css_calc_node {
	css_calc_node_type type;
	union {
		int32_t number;
		struct {
			int32_t value;
			uint32_t unit;
		} dimension;
		int32_t percentage;
		struct {
			uint8_t op;
			void *left;    /* css_calc_node* */
			void *right;   /* css_calc_node* */
		} op;
		struct {
			uint8_t func;
			void **args;   /* css_calc_node** */
			uint32_t nargs;
		} function;
		struct {
			void *var_name;       /* lwc_string* */
			void *fallback;       /* css_calc_node* */
		} var;
	} data;
} css_calc_node;

typedef struct css_calc_context {
	int32_t containing_block_width;
	int32_t containing_block_height;
	int32_t font_size;
	int32_t root_font_size;
	int32_t line_height;
	int32_t cblock_width;   /* actual pixel width of containing block (consumer use) */
	int32_t cblock_height;  /* actual pixel height of containing block (consumer use) */
	int32_t viewport_width; /* vw in pixels */
	int32_t viewport_height;/* vh in pixels */
	float   density;        /* DPI scale factor */
	bool    pct_is_height;  /* if true, % resolves against cblock_height; else cblock_width */
} css_calc_context;

/* Public API: evaluate a calc expression tree */
css_error css__calc_evaluate(css_calc_node *expr,
		css_calc_context *context, int32_t *result, uint32_t *unit);
css_error css__calc_destroy(css_calc_node *expr);

/* CSS3: Gradients */
typedef struct css_gradient_stop {
	uint32_t color;
	css_fixed position;
	uint32_t unit;
	bool has_position;
	css_fixed second_position;
	uint32_t second_unit;
	bool has_second_position;
	css_fixed hint;
	uint32_t hint_unit;
	bool has_hint;
} css_gradient_stop;

typedef struct css_linear_gradient {
	css_fixed angle;
	uint32_t angle_unit;
	css_gradient_stop *stops;
	uint32_t num_stops;
	bool repeating;
} css_linear_gradient;

typedef enum css_gradient_position_anchor {
	CSS_GRADIENT_POSITION_START = 0,
	CSS_GRADIENT_POSITION_CENTER = 1,
	CSS_GRADIENT_POSITION_END = 2
} css_gradient_position_anchor;

typedef struct css_radial_gradient {
	uint32_t shape;
	uint32_t size;
	css_fixed size_x;
	css_fixed size_y;
	uint32_t size_x_unit;
	uint32_t size_y_unit;
	css_fixed pos_x;
	css_fixed pos_y;
	uint32_t pos_x_unit;
	uint32_t pos_y_unit;
	uint8_t pos_x_anchor;
	uint8_t pos_y_anchor;
	css_gradient_stop *stops;
	uint32_t num_stops;
	bool repeating;
} css_radial_gradient;

typedef struct css_conic_gradient {
	css_fixed angle;
	uint32_t angle_unit;
	css_fixed pos_x;
	css_fixed pos_y;
	uint32_t pos_x_unit;
	uint32_t pos_y_unit;
	uint8_t pos_x_anchor;
	uint8_t pos_y_anchor;
	css_gradient_stop *stops;
	uint32_t num_stops;
	bool repeating;
} css_conic_gradient;

/* Gradient type enumeration */
typedef enum css_gradient_type {
	CSS_GRADIENT_TYPE_NONE   = 0,
	CSS_GRADIENT_TYPE_LINEAR = 1,
	CSS_GRADIENT_TYPE_RADIAL = 2,
	CSS_GRADIENT_TYPE_CONIC  = 3
} css_gradient_type;

/* Union wrapper for all gradient types */
typedef struct css_gradient {
	css_gradient_type type;
	union {
		css_linear_gradient linear;
		css_radial_gradient radial;
		css_conic_gradient conic;
	};
} css_gradient;

/* Optional computed-style payload.  Keeping the count in this allocation
 * leaves only one pointer in every css_computed_style. */
typedef struct css_computed_gradient_list {
	uint32_t count;
	css_gradient gradients[];
} css_computed_gradient_list;

typedef enum css_filter_function_type {
	CSS_FILTER_FUNCTION_BLUR,
	CSS_FILTER_FUNCTION_BRIGHTNESS,
	CSS_FILTER_FUNCTION_CONTRAST,
	CSS_FILTER_FUNCTION_GRAYSCALE,
	CSS_FILTER_FUNCTION_HUE_ROTATE,
	CSS_FILTER_FUNCTION_INVERT,
	CSS_FILTER_FUNCTION_OPACITY,
	CSS_FILTER_FUNCTION_SATURATE,
	CSS_FILTER_FUNCTION_SEPIA,
	CSS_FILTER_FUNCTION_DROP_SHADOW,
	CSS_FILTER_FUNCTION_URL
} css_filter_function_type;

/** Maximum number of functions accepted in one filter declaration. */
#define CSS_FILTER_MAX_FUNCTIONS 64

typedef struct css_filter_value {
	/* CSS_UNIT_CALC stores an index into the owning style's calc arena;
	 * all other units store a css_fixed scalar. */
	css_fixed value;
	css_unit unit;
} css_filter_value;

typedef struct css_filter_drop_shadow {
	/* Each length may contain a normal scalar/unit pair or a CALC arena
	 * index. When color_is_current_color is true, color is not used. */
	css_filter_value offset_x;
	css_filter_value offset_y;
	css_filter_value blur_radius;
	css_color color;
	bool color_is_current_color;
} css_filter_drop_shadow;

typedef struct css_filter_function {
	css_filter_function_type type;
	union {
		css_filter_value value;
		css_filter_drop_shadow drop_shadow;
		lwc_string *url;
	} data;
} css_filter_function;

typedef struct css_computed_filter_list {
	uint32_t count;
	css_filter_function items[];
} css_computed_filter_list;

/* CSS3: @keyframes */
typedef struct css_keyframe_selector {
	uint8_t type;
	int32_t percentage;
} css_keyframe_selector;

typedef struct css_keyframe {
	css_keyframe_selector *selectors;
	uint32_t num_selectors;
	void *style;           /* css_style* */
	struct css_keyframe *next;
} css_keyframe;

typedef struct css_keyframes_rule {
	void *name;            /* lwc_string* */
	css_keyframe *first_frame;
	css_keyframe *last_frame;
	uint32_t frame_count;
} css_keyframes_rule;

/* CSS3: Animation Properties */
typedef struct css_animation {
	void *name;            /* lwc_string* */
	int32_t duration;
	void *timing;          /* css_easing_function* */
	int32_t delay;
	int32_t iteration_count;
	uint8_t direction;
	uint8_t fill_mode;
	uint8_t play_state;
} css_animation;

/* CSS3: Transition Properties */
typedef struct css_transition {
	uint32_t property;
	int32_t duration;
	void *timing;          /* css_easing_function* */
	int32_t delay;
} css_transition;

/* CSS3: Easing Functions */
typedef struct css_easing_function {
	uint8_t type;
	union {
		struct {
			int32_t x1, y1, x2, y2;
		} cubic_bezier;
		struct {
			int32_t *steps;
			uint32_t num_steps;
		} steps;
	} data;
} css_easing_function;

/* CSS3: @supports Condition */
typedef enum {
	CSS_SUPPORTS_CONDITION_DECLARATION,
	CSS_SUPPORTS_CONDITION_AND,
	CSS_SUPPORTS_CONDITION_OR,
	CSS_SUPPORTS_CONDITION_NOT
} css_supports_condition_type;

typedef struct css_supports_condition {
	css_supports_condition_type type;
	union {
		struct {
			void *property;    /* lwc_string* */
			void *value;       /* css_token* */
		} declaration;
		struct {
			void *left;        /* css_supports_condition* */
			void *right;       /* css_supports_condition* */
		} binary;
		void *child;           /* css_supports_condition* for NOT */
	} data;
} css_supports_condition;

/* CSS3: @layer */
typedef struct css_layer {
	void *name;            /* lwc_string* */
	struct css_layer *parent;
	struct css_layer **children;
	uint32_t num_children;
	uint32_t priority;
} css_layer;

typedef struct css_layer_stack {
	css_layer **layers;
	uint32_t num_layers;
	css_layer *current;
} css_layer_stack;

/* CSS3: @container */
typedef enum {
	CSS_CONTAINER_CONDITION_SIZE,
	CSS_CONTAINER_CONDITION_STYLE,
	CSS_CONTAINER_CONDITION_AND,
	CSS_CONTAINER_CONDITION_OR,
	CSS_CONTAINER_CONDITION_NOT
} css_container_condition_type;

typedef struct css_container_condition {
	css_container_condition_type type;
	union {
		struct {
			uint32_t feature;
			int32_t value;
			uint32_t unit;
		} size;
		struct {
			void *property;    /* lwc_string* */
			void *value;       /* css_token* */
		} style;
		struct {
			void *left;        /* css_container_condition* */
			void *right;       /* css_container_condition* */
		} binary;
		void *child;           /* css_container_condition* for NOT */
	} data;
} css_container_condition;

typedef struct css_container {
	int32_t width;
	int32_t height;
	void *style;           /* css_computed_style* */
} css_container;

/* CSS Transforms Level 1: computed 2D transform list. A CSS_UNIT_CALC
 * argument stores a computed-style calc index in value. */
typedef enum css_transform_function_type {
	CSS_TRANSFORM_FUNCTION_MATRIX,
	CSS_TRANSFORM_FUNCTION_TRANSLATE,
	CSS_TRANSFORM_FUNCTION_TRANSLATE_X,
	CSS_TRANSFORM_FUNCTION_TRANSLATE_Y,
	CSS_TRANSFORM_FUNCTION_SCALE,
	CSS_TRANSFORM_FUNCTION_SCALE_X,
	CSS_TRANSFORM_FUNCTION_SCALE_Y,
	CSS_TRANSFORM_FUNCTION_ROTATE,
	CSS_TRANSFORM_FUNCTION_SKEW,
	CSS_TRANSFORM_FUNCTION_SKEW_X,
	CSS_TRANSFORM_FUNCTION_SKEW_Y
} css_transform_function_type;

typedef struct css_transform_value {
	css_fixed value;
	css_unit unit;
} css_transform_value;

typedef struct css_transform_function {
	css_transform_function_type type;
	uint8_t nargs;
	css_transform_value args[6];
} css_transform_function;

#ifdef __cplusplus
}
#endif

#endif

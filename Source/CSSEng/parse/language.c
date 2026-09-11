/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *		  http://www.opensource.org/licenses/mit-license.php
 * Copyright 2008 John-Mark Bell <jmb@netsurf-browser.org>
 */

#include <assert.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#include "parser-utils/stack.h"

#include "select/stylesheet.h"
#include "lex/lex.h"
#include "parse/font_face.h"
#include "parse/important.h"
#include "parse/language.h"
#include "parse/mq.h"
#include "parse/parse.h"
#include "parse/propstrings.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

#include "utils/parserutilserror.h"
#include "utils/utils.h"

#include "csseng-properties.h"

/**
 * Mapping from propstrings enum index (ALIGN_CONTENT, ALIGN_ITEMS, ...)
 * to css_properties_e (CSS_PROP_ALIGN_CONTENT, CSS_PROP_ALIGN_ITEMS, ...).
 *
 * Index into this array: i - FIRST_PROP (where i is from the propstrings enum).
 * Shorthand properties that have no CSS_PROP_* equivalent map to CSS_N_PROPERTIES.
 */
static const uint16_t propstring_to_css_prop[] = {
	/*   0 */ CSS_PROP_ALIGN_CONTENT,           /* ALIGN_CONTENT */
	/*   1 */ CSS_PROP_ALIGN_ITEMS,             /* ALIGN_ITEMS */
	/*   2 */ CSS_PROP_ALIGN_SELF,              /* ALIGN_SELF */
	/*   3 */ CSS_PROP_ASPECT_RATIO,            /* ASPECT_RATIO */
	/*   3 */ CSS_PROP_AZIMUTH,                 /* AZIMUTH */
	/*   4 */ CSS_SHORTHAND_BACKGROUND,           /* BACKGROUND (shorthand) */
	/*   5 */ CSS_PROP_BACKGROUND_ATTACHMENT,    /* BACKGROUND_ATTACHMENT */
	/*   6 */ CSS_PROP_BACKGROUND_CLIP,          /* BACKGROUND_CLIP */
	/*   7 */ CSS_PROP_BACKGROUND_COLOR,         /* BACKGROUND_COLOR */
	/*   8 */ CSS_PROP_BACKGROUND_IMAGE,         /* BACKGROUND_IMAGE */
	/*   9 */ CSS_PROP_BACKGROUND_ORIGIN,        /* BACKGROUND_ORIGIN */
	/*  10 */ CSS_PROP_BACKGROUND_POSITION,      /* BACKGROUND_POSITION */
	/*  11 */ CSS_PROP_BACKGROUND_REPEAT,        /* BACKGROUND_REPEAT */
	/*  12 */ CSS_SHORTHAND_BORDER,               /* BORDER (shorthand) */
	/*  13 */ CSS_SHORTHAND_BORDER_BOTTOM,       /* BORDER_BOTTOM (shorthand) */
	/*  14 */ CSS_PROP_BORDER_BOTTOM_COLOR,      /* BORDER_BOTTOM_COLOR */
	/*  15 */ CSS_PROP_BORDER_BOTTOM_STYLE,      /* BORDER_BOTTOM_STYLE */
	/*  16 */ CSS_PROP_BORDER_BOTTOM_WIDTH,      /* BORDER_BOTTOM_WIDTH */
	/*  17 */ CSS_SHORTHAND_BORDER_IMAGE,        /* BORDER_IMAGE (shorthand) */
	/*  18 */ CSS_PROP_BORDER_IMAGE_SOURCE,      /* BORDER_IMAGE_SOURCE */
	/*  19 */ CSS_PROP_BORDER_IMAGE_SLICE,       /* BORDER_IMAGE_SLICE */
	/*  20 */ CSS_PROP_BORDER_IMAGE_WIDTH,       /* BORDER_IMAGE_WIDTH */
	/*  21 */ CSS_PROP_BORDER_IMAGE_OUTSET,      /* BORDER_IMAGE_OUTSET */
	/*  22 */ CSS_PROP_BORDER_IMAGE_REPEAT,      /* BORDER_IMAGE_REPEAT */
	/*  23 */ CSS_SHORTHAND_BORDER_RADIUS,       /* BORDER_RADIUS (shorthand) */
	/*  24 */ CSS_PROP_BORDER_COLLAPSE,          /* BORDER_COLLAPSE */
	/*  25 */ CSS_SHORTHAND_BORDER_COLOR,        /* BORDER_COLOR (shorthand) */
	/*  26 */ CSS_SHORTHAND_BORDER_LEFT,         /* BORDER_LEFT (shorthand) */
	/*  27 */ CSS_PROP_BORDER_LEFT_COLOR,        /* BORDER_LEFT_COLOR */
	/*  28 */ CSS_PROP_BORDER_LEFT_STYLE,        /* BORDER_LEFT_STYLE */
	/*  29 */ CSS_PROP_BORDER_LEFT_WIDTH,        /* BORDER_LEFT_WIDTH */
	/*  30 */ CSS_SHORTHAND_BORDER_RIGHT,        /* BORDER_RIGHT (shorthand) */
	/*  31 */ CSS_PROP_BORDER_RIGHT_COLOR,       /* BORDER_RIGHT_COLOR */
	/*  32 */ CSS_PROP_BORDER_RIGHT_STYLE,       /* BORDER_RIGHT_STYLE */
	/*  33 */ CSS_PROP_BORDER_RIGHT_WIDTH,       /* BORDER_RIGHT_WIDTH */
	/*  34 */ CSS_PROP_BORDER_SPACING,           /* BORDER_SPACING */
	/*  35 */ CSS_SHORTHAND_BORDER_STYLE,        /* BORDER_STYLE (shorthand) */
	/*  36 */ CSS_SHORTHAND_BORDER_TOP,          /* BORDER_TOP (shorthand) */
	/*  37 */ CSS_PROP_BORDER_TOP_COLOR,         /* BORDER_TOP_COLOR */
	/*  38 */ CSS_PROP_BORDER_TOP_STYLE,         /* BORDER_TOP_STYLE */
	/*  39 */ CSS_PROP_BORDER_TOP_WIDTH,         /* BORDER_TOP_WIDTH */
	/*  40 */ CSS_SHORTHAND_BORDER_WIDTH,        /* BORDER_WIDTH (shorthand) */
	/*  41 */ CSS_PROP_BOTTOM,                   /* BOTTOM */
	/*  42 */ CSS_PROP_BOX_SIZING,              /* BOX_SIZING */
	/*  43 */ CSS_PROP_BREAK_AFTER,              /* BREAK_AFTER */
	/*  44 */ CSS_PROP_BREAK_BEFORE,             /* BREAK_BEFORE */
	/*  45 */ CSS_PROP_BREAK_INSIDE,             /* BREAK_INSIDE */
	/*  46 */ CSS_PROP_CAPTION_SIDE,             /* CAPTION_SIDE */
	/*  47 */ CSS_PROP_CLEAR,                    /* CLEAR */
	/*  48 */ CSS_PROP_CLIP,                     /* CLIP */
	/*  49 */ CSS_PROP_COLOR,                    /* COLOR */
	/*  50 */ CSS_SHORTHAND_COLUMNS,             /* COLUMNS (shorthand) */
	/*  51 */ CSS_PROP_COLUMN_COUNT,             /* COLUMN_COUNT */
	/*  52 */ CSS_PROP_COLUMN_FILL,              /* COLUMN_FILL */
	/*  53 */ CSS_PROP_COLUMN_GAP,               /* COLUMN_GAP */
	/*  54 */ CSS_SHORTHAND_COLUMN_RULE,         /* COLUMN_RULE (shorthand) */
	/*  55 */ CSS_PROP_COLUMN_RULE_COLOR,        /* COLUMN_RULE_COLOR */
	/*  56 */ CSS_PROP_COLUMN_RULE_STYLE,        /* COLUMN_RULE_STYLE */
	/*  57 */ CSS_PROP_COLUMN_RULE_WIDTH,        /* COLUMN_RULE_WIDTH */
	/*  58 */ CSS_PROP_COLUMN_SPAN,              /* COLUMN_SPAN */
	/*  59 */ CSS_PROP_COLUMN_WIDTH,             /* COLUMN_WIDTH */
	/*  60 */ CSS_PROP_CONTENT,                  /* CONTENT */
	/*  61 */ CSS_PROP_COUNTER_INCREMENT,        /* COUNTER_INCREMENT */
	/*  62 */ CSS_PROP_COUNTER_RESET,            /* COUNTER_RESET */
	/*  63 */ CSS_SHORTHAND_CUE,                 /* CUE (shorthand) */
	/*  64 */ CSS_PROP_CUE_AFTER,                /* CUE_AFTER */
	/*  65 */ CSS_PROP_CUE_BEFORE,               /* CUE_BEFORE */
	/*  66 */ CSS_PROP_CURSOR,                   /* CURSOR */
	/*  67 */ CSS_PROP_DIRECTION,                /* DIRECTION */
	/*  68 */ CSS_PROP_DISPLAY,                  /* DISPLAY */
	/*  69 */ CSS_PROP_ELEVATION,                /* ELEVATION */
	/*  70 */ CSS_PROP_EMPTY_CELLS,              /* EMPTY_CELLS */
	/*  71 */ CSS_SHORTHAND_FLEX,                /* FLEX (shorthand) */
	/*  72 */ CSS_PROP_FLEX_BASIS,               /* FLEX_BASIS */
	/*  73 */ CSS_PROP_FLEX_DIRECTION,           /* FLEX_DIRECTION */
	/*  74 */ CSS_SHORTHAND_FLEX_FLOW,           /* FLEX_FLOW (shorthand) */
	/*  75 */ CSS_PROP_FLEX_GROW,                /* FLEX_GROW */
	/*  76 */ CSS_PROP_FLEX_SHRINK,              /* FLEX_SHRINK */
	/*  77 */ CSS_PROP_FLEX_WRAP,                /* FLEX_WRAP */
	/*  78 */ CSS_PROP_FLOAT,                    /* LIBCSS_FLOAT */
	/*  79 */ CSS_SHORTHAND_FONT,                /* FONT (shorthand) */
	/*  80 */ CSS_PROP_FONT_FAMILY,              /* FONT_FAMILY */
	/*  81 */ CSS_PROP_FONT_SIZE,                /* FONT_SIZE */
	/*  82 */ CSS_PROP_FONT_STYLE,               /* FONT_STYLE */
	/*  83 */ CSS_PROP_FONT_VARIANT,             /* FONT_VARIANT */
	/*  84 */ CSS_PROP_FONT_WEIGHT,              /* FONT_WEIGHT */
	/*  85 */ CSS_PROP_HEIGHT,                   /* HEIGHT */
	/*  86 */ CSS_SHORTHAND_INSET,               /* INSET_PROPERTY (shorthand) */
	/*  87 */ CSS_PROP_JUSTIFY_CONTENT,          /* JUSTIFY_CONTENT */
	/*  87 */ CSS_PROP_LEFT,                     /* LEFT */
	/*  88 */ CSS_PROP_LETTER_SPACING,           /* LETTER_SPACING */
	/*  89 */ CSS_PROP_LINE_HEIGHT,              /* LINE_HEIGHT */
	/*  90 */ CSS_SHORTHAND_LIST_STYLE,          /* LIST_STYLE (shorthand) */
	/*  91 */ CSS_PROP_LIST_STYLE_IMAGE,         /* LIST_STYLE_IMAGE */
	/*  92 */ CSS_PROP_LIST_STYLE_POSITION,      /* LIST_STYLE_POSITION */
	/*  93 */ CSS_PROP_LIST_STYLE_TYPE,          /* LIST_STYLE_TYPE */
	/*  94 */ CSS_SHORTHAND_MARGIN,              /* MARGIN (shorthand) */
	/*  95 */ CSS_PROP_MARGIN_BOTTOM,            /* MARGIN_BOTTOM */
	/*  96 */ CSS_PROP_MARGIN_LEFT,              /* MARGIN_LEFT */
	/*  97 */ CSS_PROP_MARGIN_RIGHT,             /* MARGIN_RIGHT */
	/*  98 */ CSS_PROP_MARGIN_TOP,               /* MARGIN_TOP */
	/*  99 */ CSS_PROP_MAX_HEIGHT,               /* MAX_HEIGHT */
	/* 100 */ CSS_PROP_MAX_WIDTH,                /* MAX_WIDTH */
	/* 101 */ CSS_PROP_MIN_HEIGHT,               /* MIN_HEIGHT */
	/* 102 */ CSS_PROP_MIN_WIDTH,                /* MIN_WIDTH */
	/* 103 */ CSS_PROP_OPACITY,                  /* OPACITY */
	/* 104 */ CSS_PROP_ORDER,                    /* ORDER */
	/* 105 */ CSS_PROP_ORPHANS,                  /* ORPHANS */
	/* 106 */ CSS_SHORTHAND_OUTLINE,             /* OUTLINE (shorthand) */
	/* 107 */ CSS_PROP_OUTLINE_COLOR,            /* OUTLINE_COLOR */
	/* 108 */ CSS_PROP_OUTLINE_STYLE,            /* OUTLINE_STYLE */
	/* 109 */ CSS_PROP_OUTLINE_WIDTH,            /* OUTLINE_WIDTH */
	/* 110 */ CSS_SHORTHAND_OVERFLOW,            /* OVERFLOW (shorthand) */
	/* 111 */ CSS_PROP_OVERFLOW_X,               /* OVERFLOW_X */
	/* 112 */ CSS_PROP_OVERFLOW_Y,               /* OVERFLOW_Y */
	/* 113 */ CSS_SHORTHAND_PADDING,             /* PADDING (shorthand) */
	/* 114 */ CSS_PROP_PADDING_BOTTOM,           /* PADDING_BOTTOM */
	/* 115 */ CSS_PROP_PADDING_LEFT,             /* PADDING_LEFT */
	/* 116 */ CSS_PROP_PADDING_RIGHT,            /* PADDING_RIGHT */
	/* 117 */ CSS_PROP_PADDING_TOP,              /* PADDING_TOP */
	/* 118 */ CSS_PROP_PAGE_BREAK_AFTER,         /* PAGE_BREAK_AFTER */
	/* 119 */ CSS_PROP_PAGE_BREAK_BEFORE,        /* PAGE_BREAK_BEFORE */
	/* 120 */ CSS_PROP_PAGE_BREAK_INSIDE,        /* PAGE_BREAK_INSIDE */
	/* 121 */ CSS_SHORTHAND_PAUSE,               /* PAUSE (shorthand) */
	/* 122 */ CSS_PROP_PAUSE_AFTER,              /* PAUSE_AFTER */
	/* 123 */ CSS_PROP_PAUSE_BEFORE,             /* PAUSE_BEFORE */
	/* 124 */ CSS_PROP_PITCH_RANGE,              /* PITCH_RANGE */
	/* 125 */ CSS_PROP_PITCH,                    /* PITCH */
	/* 126 */ CSS_PROP_PLAY_DURING,              /* PLAY_DURING */
	/* 127 */ CSS_PROP_POSITION,                 /* POSITION */
	/* 128 */ CSS_PROP_QUOTES,                   /* QUOTES */
	/* 129 */ CSS_PROP_RICHNESS,                 /* RICHNESS */
	/* 130 */ CSS_PROP_RIGHT,                    /* RIGHT */
	/* 131 */ CSS_PROP_SPEAK_HEADER,             /* SPEAK_HEADER */
	/* 132 */ CSS_PROP_SPEAK_NUMERAL,            /* SPEAK_NUMERAL */
	/* 133 */ CSS_PROP_SPEAK_PUNCTUATION,        /* SPEAK_PUNCTUATION */
	/* 134 */ CSS_PROP_SPEAK,                    /* SPEAK */
	/* 135 */ CSS_PROP_SPEECH_RATE,              /* SPEECH_RATE */
	/* 136 */ CSS_PROP_STRESS,                   /* STRESS */
	/* 137 */ CSS_PROP_TABLE_LAYOUT,             /* TABLE_LAYOUT */
	/* 138 */ CSS_PROP_TEXT_ALIGN,               /* TEXT_ALIGN */
	/* 139 */ CSS_PROP_TEXT_DECORATION,          /* TEXT_DECORATION */
	/* 140 */ CSS_PROP_TEXT_INDENT,              /* TEXT_INDENT */
	/* 141 */ CSS_PROP_TEXT_TRANSFORM,           /* TEXT_TRANSFORM */
	/* 142 */ CSS_PROP_TOP,                      /* TOP */
	/* 143 */ CSS_PROP_UNICODE_BIDI,             /* UNICODE_BIDI */
	/* 144 */ CSS_PROP_VERTICAL_ALIGN,           /* VERTICAL_ALIGN */
	/* 145 */ CSS_PROP_VISIBILITY,               /* VISIBILITY */
	/* 146 */ CSS_PROP_VOICE_FAMILY,             /* VOICE_FAMILY */
	/* 147 */ CSS_PROP_VOLUME,                   /* VOLUME */
	/* 148 */ CSS_PROP_WHITE_SPACE,              /* WHITE_SPACE */
	/* 149 */ CSS_PROP_WIDOWS,                   /* WIDOWS */
	/* 150 */ CSS_PROP_WIDTH,                    /* WIDTH */
	/* 151 */ CSS_PROP_WORD_SPACING,             /* WORD_SPACING */
	/* 152 */ CSS_PROP_WRITING_MODE,             /* WRITING_MODE */
	/* 153 */ CSS_PROP_Z_INDEX,                  /* Z_INDEX */
	/* 154 */ CSS_PROP_GRID_TEMPLATE_COLUMNS,    /* GRID_TEMPLATE_COLUMNS */
	/* 155 */ CSS_PROP_GRID_TEMPLATE_ROWS,       /* GRID_TEMPLATE_ROWS */
	/* 156 */ CSS_PROP_GRID_COLUMN_START,        /* GRID_COLUMN_START */
	/* 157 */ CSS_PROP_GRID_COLUMN_END,          /* GRID_COLUMN_END */
	/* 158 */ CSS_PROP_GRID_ROW_START,           /* GRID_ROW_START */
	/* 159 */ CSS_PROP_GRID_ROW_END,             /* GRID_ROW_END */
	/* 160 */ CSS_PROP_BORDER_TOP_LEFT_RADIUS,   /* BORDER_TOP_LEFT_RADIUS */
	/* 161 */ CSS_PROP_BORDER_TOP_RIGHT_RADIUS,  /* BORDER_TOP_RIGHT_RADIUS */
	/* 162 */ CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS, /* BORDER_BOTTOM_LEFT_RADIUS */
	/* 163 */ CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS, /* BORDER_BOTTOM_RIGHT_RADIUS */
	/* 164 */ CSS_PROP_TEXT_ALIGN_LAST,          /* TEXT_ALIGN_LAST */
	/* 165 */ CSS_PROP_TEXT_JUSTIFY,             /* TEXT_JUSTIFY */
	/* 166 */ CSS_PROP_TEXT_OVERFLOW,            /* TEXT_OVERFLOW */
	/* 167 */ CSS_PROP_TEXT_SHADOW,              /* TEXT_SHADOW */
	/* 168 */ CSS_PROP_WORD_BREAK,               /* WORD_BREAK */
	/* 169 */ CSS_PROP_WORD_WRAP,                /* WORD_WRAP */
	/* 170 */ CSS_PROP_BASELINE_SHIFT,           /* BASELINE_SHIFT */
	/* 171 */ CSS_PROP_CLIP_PATH,                /* CLIP_PATH */
	/* 172 */ CSS_PROP_CLIP_RULE,                /* CLIP_RULE */
	/* 173 */ CSS_PROP_COMP_OP,                  /* COMP_OP */
	/* 174 */ CSS_PROP_ENABLE_BACKGROUND,        /* ENABLE_BACKGROUND */
	/* 175 */ CSS_PROP_FILL,                     /* FILL */
	/* 176 */ CSS_PROP_FILL_OPACITY,             /* FILL_OPACITY */
	/* 177 */ CSS_PROP_FILL_RULE,                /* FILL_RULE */
	/* 178 */ CSS_PROP_FILTER,                   /* FILTER */
	/* 179 */ CSS_PROP_FLOOD_COLOR,              /* FLOOD_COLOR */
	/* 180 */ CSS_PROP_FLOOD_OPACITY,            /* FLOOD_OPACITY */
	/* 181 */ CSS_PROP_FONT_STRETCH,             /* FONT_STRETCH */
	/* 182 */ CSS_PROP_MARKER_START,             /* MARKER_START */
	/* 183 */ CSS_PROP_MARKER_MID,               /* MARKER_MID */
	/* 184 */ CSS_PROP_MARKER_END,               /* MARKER_END */
	/* 185 */ CSS_PROP_MASK,                     /* MASK */
	/* 186 */ CSS_PROP_SHAPE_RENDERING,          /* SHAPE_RENDERING */
	/* 187 */ CSS_PROP_STOP_COLOR,               /* STOP_COLOR */
	/* 188 */ CSS_PROP_STOP_OPACITY,             /* STOP_OPACITY */
	/* 189 */ CSS_PROP_STROKE,                   /* STROKE */
	/* 190 */ CSS_PROP_STROKE_WIDTH,             /* STROKE_WIDTH */
	/* 191 */ CSS_PROP_STROKE_OPACITY,           /* STROKE_OPACITY */
	/* 192 */ CSS_PROP_STROKE_DASHARRAY,         /* STROKE_DASHARRAY */
	/* 193 */ CSS_PROP_STROKE_DASHOFFSET,        /* STROKE_DASHOFFSET */
	/* 194 */ CSS_PROP_STROKE_LINECAP,           /* STROKE_LINECAP */
	/* 195 */ CSS_PROP_STROKE_LINEJOIN,          /* STROKE_LINEJOIN */
	/* 196 */ CSS_PROP_STROKE_MITERLIMIT,        /* STROKE_MITERLIMIT */
	/* 197 */ CSS_PROP_TEXT_ANCHOR,              /* TEXT_ANCHOR */
	/* 198 */ CSS_PROP_TEXT_RENDERING,           /* TEXT_RENDERING */
	/* 199 */ CSS_PROP_TRANSFORM,                /* TRANSFORM */
	/* 200 */ CSS_PROP_TRANSFORM_ORIGIN,         /* TRANSFORM_ORIGIN */
	/* 200 */ CSS_PROP_APPEARANCE,               /* APPEARANCE */
	/* 201 */ CSS_PROP_FOIL_COLOR_INFO,          /* FOIL_COLOR_INFO */
	/* 202 */ CSS_PROP_FOIL_COLOR_WARNING,       /* FOIL_COLOR_WARNING */
	/* 203 */ CSS_PROP_FOIL_COLOR_DANGER,        /* FOIL_COLOR_DANGER */
	/* 204 */ CSS_PROP_FOIL_COLOR_SUCCESS,       /* FOIL_COLOR_SUCCESS */
	/* 205 */ CSS_PROP_FOIL_COLOR_PRIMARY,       /* FOIL_COLOR_PRIMARY */
	/* 206 */ CSS_PROP_FOIL_COLOR_SECONDARY,     /* FOIL_COLOR_SECONDARY */
	/* 207 */ CSS_PROP_FOIL_CANDIDATE_MARKS,     /* FOIL_CANDIDATE_MARKS */
	/* 208 */ CSS_PROP_BACKGROUND_SIZE,          /* BACKGROUND_SIZE */
	/* 209 */ CSS_PROP_ROW_GAP,                  /* ROW_GAP */
	/* 210 */ CSS_SHORTHAND_GAP,                 /* GAP (shorthand) */
	/* 211 */ CSS_SHORTHAND_GRID_GAP,            /* GRID_GAP (shorthand) */
	/* 212 */ CSS_PROP_GRID_TEMPLATE_AREAS,      /* GRID_TEMPLATE_AREAS */
	/* 213 */ CSS_PROP_GRID_AUTO_FLOW,           /* GRID_AUTO_FLOW */
	/* 214 */ CSS_PROP_GRID_AUTO_ROWS,           /* GRID_AUTO_ROWS */
	/* 215 */ CSS_PROP_GRID_AUTO_COLUMNS,        /* GRID_AUTO_COLUMNS */
	/* 216 */ CSS_SHORTHAND_GRID_TEMPLATE,       /* GRID_SHORTHAND (shorthand) */
	/* 217 */ CSS_PROP_GRID_AREA,                /* GRID_AREA */
	/* 218 */ CSS_PROP_BOX_SHADOW,               /* BOX_SHADOW */
	/* 219 */ CSS_N_PROPERTIES,                  /* CUSTOM_PROPERTY (special) */
	/* 220 */ CSS_N_PROPERTIES,                  /* VAR (special) */
};

typedef struct context_entry {
	css_parser_event type;		/**< Type of entry */
	void *data;			/**< Data for context */
} context_entry;

static const size_t css__serialized_value_max = 64 * 1024;

static css_error css__ensure_serialized_value_buffer_capacity(char **buf,
		size_t *cap, size_t len, size_t extra_needed)
{
	size_t required;
	size_t new_cap;
	char *tmp;

	if (buf == NULL || cap == NULL) {
		return CSS_BADPARM;
	}

	if (len > css__serialized_value_max ||
			extra_needed > css__serialized_value_max - len) {
		return CSS_NOMEM;
	}

	required = len + extra_needed;
	if (required <= *cap) {
		return CSS_OK;
	}

	new_cap = (*cap == 0) ? 64 : *cap;
	while (required > new_cap) {
		if (new_cap >= css__serialized_value_max) {
			return CSS_NOMEM;
		}

		new_cap *= 2;
		if (new_cap > css__serialized_value_max) {
			new_cap = css__serialized_value_max;
		}
	}

	tmp = realloc(*buf, new_cap);
	if (tmp == NULL) {
		return CSS_NOMEM;
	}

	*buf = tmp;
	*cap = new_cap;
	return CSS_OK;
}

/* Event handlers */
static css_error language_handle_event(css_parser_event type,
		const parserutils_vector *tokens, void *pw);
static css_error handleStartStylesheet(css_language *c,
		const parserutils_vector *vector);
static css_error handleEndStylesheet(css_language *c,
		const parserutils_vector *vector);
static css_error handleStartRuleset(css_language *c,
		const parserutils_vector *vector);
static css_error handleEndRuleset(css_language *c,
		const parserutils_vector *vector);
static css_error handleStartAtRule(css_language *c,
		const parserutils_vector *vector);
static css_error handleEndAtRule(css_language *c,
		const parserutils_vector *vector);
static css_error handleStartBlock(css_language *c,
		const parserutils_vector *vector);
static css_error handleEndBlock(css_language *c,
		const parserutils_vector *vector);
static css_error handleBlockContent(css_language *c,
		const parserutils_vector *vector);
static css_error handleEndBlockContent(css_language *c,
		const parserutils_vector *vector);
static css_error handleDeclaration(css_language *c,
		const parserutils_vector *vector);

/* At-rule parsing */
static css_error addNamespace(css_language *c,
		lwc_string *prefix, lwc_string *uri);
static css_error lookupNamespace(css_language *c,
		lwc_string *prefix, lwc_string **uri);

/* Selector list parsing */
static css_error parseClass(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector_detail *specific);
static css_error parseAttrib(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector_detail *specific);
static css_error parseNth(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector_detail_value *value);
static css_error parsePseudo(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool in_not, css_selector_detail *specific);
static css_error parseSpecific(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool in_not, css_selector_detail *specific);
static css_error parseAppendSpecific(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **parent);
static css_error parseSelectorSpecifics(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **parent);
static css_error parseTypeSelector(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_qname *qname);
static css_error parseSimpleSelector(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **result);
static css_error parseCombinator(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_combinator *result);
static css_error parseSelector(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **result);
static css_error parseSelectorList(css_language *c,
		const parserutils_vector *vector, css_rule *rule);

/* Declaration parsing */
static css_error parseProperty(css_language *c,
		const css_token *property, const parserutils_vector *vector,
		int *ctx, css_rule *rule);

/**
 * Create a CSS language parser
 *
 * \param sheet	    The stylesheet object to parse for
 * \param parser    The core parser object to use
 * \param language  Pointer to location to receive parser object
 * \return CSS_OK on success,
 *	   CSS_BADPARM on bad parameters,
 *	   CSS_NOMEM on memory exhaustion
 */
css_error css__language_create(css_stylesheet *sheet, css_parser *parser,
		void **language)
{
	css_language *c;
	css_parser_optparams params;
	parserutils_error perror;
	css_error error;

	if (sheet == NULL || parser == NULL || language == NULL)
		return CSS_BADPARM;

	c = malloc(sizeof(css_language));
	if (c == NULL)
		return CSS_NOMEM;

	perror = parserutils_stack_create(sizeof(context_entry),
			STACK_CHUNK, &c->context);
	if (perror != PARSERUTILS_OK) {
		free(c);
		return css_error_from_parserutils_error(perror);
	}

	params.event_handler.handler = language_handle_event;
	params.event_handler.pw = c;
	error = css__parser_setopt(parser, CSS_PARSER_EVENT_HANDLER, &params);
	if (error != CSS_OK) {
		parserutils_stack_destroy(c->context);
		free(c);
		return error;
	}

	c->sheet = sheet;
	c->state = CHARSET_PERMITTED;
	c->default_namespace = NULL;
	c->namespaces = NULL;
	c->num_namespaces = 0;
	c->strings = sheet->propstrings;

	*language = c;

	return CSS_OK;
}

/**
 * Destroy a CSS language parser
 *
 * \param language  The parser to destroy
 * \return CSS_OK on success, appropriate error otherwise
 */
css_error css__language_destroy(css_language *language)
{
	uint32_t i;

	if (language == NULL)
		return CSS_BADPARM;

	if (language->default_namespace != NULL)
		lwc_string_unref(language->default_namespace);

	if (language->namespaces != NULL) {
		for (i = 0; i < language->num_namespaces; i++) {
			lwc_string_unref(language->namespaces[i].prefix);
			lwc_string_unref(language->namespaces[i].uri);
		}

		free(language->namespaces);
	}

	parserutils_stack_destroy(language->context);

	free(language);

	return CSS_OK;
}

/**
 * Handler for core parser events
 *
 * \param type	  The event type
 * \param tokens  Vector of tokens read since last event, or NULL
 * \param pw	  Pointer to handler context
 * \return CSS_OK on success, CSS_INVALID to indicate parse error,
 *	   appropriate error otherwise.
 */
css_error language_handle_event(css_parser_event type,
		const parserutils_vector *tokens, void *pw)
{
	css_language *language = (css_language *) pw;

	switch (type) {
	case CSS_PARSER_START_STYLESHEET:
		return handleStartStylesheet(language, tokens);
	case CSS_PARSER_END_STYLESHEET:
		return handleEndStylesheet(language, tokens);
	case CSS_PARSER_START_RULESET:
		return handleStartRuleset(language, tokens);
	case CSS_PARSER_END_RULESET:
		return handleEndRuleset(language, tokens);
	case CSS_PARSER_START_ATRULE:
		return handleStartAtRule(language, tokens);
	case CSS_PARSER_END_ATRULE:
		return handleEndAtRule(language, tokens);
	case CSS_PARSER_START_BLOCK:
		return handleStartBlock(language, tokens);
	case CSS_PARSER_END_BLOCK:
		return handleEndBlock(language, tokens);
	case CSS_PARSER_BLOCK_CONTENT:
		return handleBlockContent(language, tokens);
	case CSS_PARSER_END_BLOCK_CONTENT:
		return handleEndBlockContent(language, tokens);
	case CSS_PARSER_DECLARATION:
		return handleDeclaration(language, tokens);
	}

	return CSS_OK;
}

/******************************************************************************
 * Parser stages							      *
 ******************************************************************************/

css_error handleStartStylesheet(css_language *c,
		const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry entry = { CSS_PARSER_START_STYLESHEET, NULL };

	UNUSED(vector);

	assert(c != NULL);

	perror = parserutils_stack_push(c->context, (void *) &entry);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	return CSS_OK;
}

css_error handleEndStylesheet(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry *entry;

	UNUSED(vector);

	assert(c != NULL);

	entry = parserutils_stack_get_current(c->context);
	if (entry == NULL || entry->type != CSS_PARSER_START_STYLESHEET)
		return CSS_INVALID;

	perror = parserutils_stack_pop(c->context, NULL);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	return CSS_OK;
}

css_error handleStartRuleset(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	css_error error;
	context_entry entry = { CSS_PARSER_START_RULESET, NULL };
	context_entry *cur;
	css_rule *parent_rule = NULL;
	css_rule *rule = NULL;

	assert(c != NULL);

	/* Retrieve parent rule from stack, if any */
	cur = parserutils_stack_get_current(c->context);
	if (cur != NULL && cur->type != CSS_PARSER_START_STYLESHEET)
		parent_rule = cur->data;

	error = css__stylesheet_rule_create(c->sheet, CSS_RULE_SELECTOR, &rule);
	if (error != CSS_OK)
		return error;

	if (vector != NULL) {
		/* Parse selectors, if there are any */
		error = parseSelectorList(c, vector, rule);
		if (error != CSS_OK) {
			css__stylesheet_rule_destroy(c->sheet, rule);
			return error;
		}
	}

	entry.data = rule;

	perror = parserutils_stack_push(c->context, (void *) &entry);
	if (perror != PARSERUTILS_OK) {
		css__stylesheet_rule_destroy(c->sheet, rule);
		return css_error_from_parserutils_error(perror);
	}

	error = css__stylesheet_add_rule(c->sheet, rule, parent_rule);
	if (error != CSS_OK) {
		parserutils_stack_pop(c->context, NULL);
		css__stylesheet_rule_destroy(c->sheet, rule);
		return error;
	}

	/* Flag that we've had a valid rule, so @import/@namespace/@charset
	 * have no effect. */
	c->state = HAD_RULE;

	/* Rule is now owned by the sheet, so no need to destroy it */

	return CSS_OK;
}

css_error handleEndRuleset(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry *entry;

	UNUSED(vector);

	assert(c != NULL);

	entry = parserutils_stack_get_current(c->context);
	if (entry == NULL || entry->type != CSS_PARSER_START_RULESET)
		return CSS_INVALID;

	perror = parserutils_stack_pop(c->context, NULL);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	return CSS_OK;
}

css_error handleStartAtRule(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry entry = { CSS_PARSER_START_ATRULE, NULL };
	const css_token *token = NULL;
	const css_token *atkeyword = NULL;
	int32_t ctx = 0;
	bool match = false;
	css_rule *rule;
	css_error error;

	/* vector contains: ATKEYWORD ws any0 */

	assert(c != NULL);

	atkeyword = parserutils_vector_iterate(vector, &ctx);

	consumeWhitespace(vector, &ctx);

	/* We now have an ATKEYWORD and the context for the start of any0, if
	 * there is one */
	assert(atkeyword != NULL && atkeyword->type == CSS_TOKEN_ATKEYWORD);

	if (lwc_string_caseless_isequal(atkeyword->idata, c->strings[CHARSET],
			&match) == lwc_error_ok && match) {
		if (c->state == CHARSET_PERMITTED) {
			const css_token *charset;

			/* any0 = STRING */
			if (ctx == 0)
				return CSS_INVALID;

			charset = parserutils_vector_iterate(vector, &ctx);
			if (charset == NULL ||
					charset->type != CSS_TOKEN_STRING)
				return CSS_INVALID;

			token = parserutils_vector_iterate(vector, &ctx);
			if (token != NULL)
				return CSS_INVALID;

			error = css__stylesheet_rule_create(c->sheet,
					CSS_RULE_CHARSET, &rule);
			if (error != CSS_OK)
				return error;

			error = css__stylesheet_rule_set_charset(c->sheet, rule,
					charset->idata);
			if (error != CSS_OK) {
				css__stylesheet_rule_destroy(c->sheet, rule);
				return error;
			}

			error = css__stylesheet_add_rule(c->sheet, rule, NULL);
			if (error != CSS_OK) {
				css__stylesheet_rule_destroy(c->sheet, rule);
				return error;
			}

			/* Rule is now owned by the sheet,
			 * so no need to destroy it */

			c->state = IMPORT_PERMITTED;
		} else {
			return CSS_INVALID;
		}
	} else if (lwc_string_caseless_isequal(atkeyword->idata,
			c->strings[LIBCSS_IMPORT], &match) == lwc_error_ok &&
			match) {
		if (c->state <= IMPORT_PERMITTED) {
			lwc_string *url;
			css_mq_query *media = NULL;

			/* any0 = (STRING | URI) ws (media query)? */
			const css_token *uri =
				parserutils_vector_iterate(vector, &ctx);
			if (uri == NULL || (uri->type != CSS_TOKEN_STRING &&
					uri->type != CSS_TOKEN_URI))
				return CSS_INVALID;

			consumeWhitespace(vector, &ctx);

			/* Parse media list */
			error = css__mq_parse_media_list(
					c->strings, vector, &ctx, &media);
			if (error == CSS_NOMEM) {
				return error;
			} else if (media == NULL) {
				/* Fall back to default media: "all". */
				media = calloc(1, sizeof(*media));
				if (media == NULL) {
					return CSS_NOMEM;
				}
				media->type = CSS_MEDIA_ALL;
			}

			/* Create rule */
			error = css__stylesheet_rule_create(c->sheet,
					CSS_RULE_IMPORT, &rule);
			if (error != CSS_OK) {
				css__mq_query_destroy(media);
				return error;
			}

			/* Resolve import URI */
			error = c->sheet->resolve(c->sheet->resolve_pw,
					c->sheet->url,
					uri->idata, &url);
			if (error != CSS_OK) {
				css__stylesheet_rule_destroy(c->sheet, rule);
				css__mq_query_destroy(media);
				return error;
			}

			/* Inform rule of it */
			error = css__stylesheet_rule_set_nascent_import(c->sheet,
					rule, url, media);
			if (error != CSS_OK) {
				lwc_string_unref(url);
				css__stylesheet_rule_destroy(c->sheet, rule);
				css__mq_query_destroy(media);
				return error;
			}

			/* Inform client of need for import */
			if (c->sheet->import != NULL) {
				error = c->sheet->import(c->sheet->import_pw,
						c->sheet, url);
				if (error != CSS_OK) {
					lwc_string_unref(url);
					css__stylesheet_rule_destroy(c->sheet,
							rule);
					return error;
				}
			}

			/* No longer care about url */
			lwc_string_unref(url);

			/* Add rule to sheet */
			error = css__stylesheet_add_rule(c->sheet, rule, NULL);
			if (error != CSS_OK) {
				css__stylesheet_rule_destroy(c->sheet, rule);
				return error;
			}

			/* Rule is now owned by the sheet,
			 * so no need to destroy it */

			c->state = IMPORT_PERMITTED;
		} else {
			return CSS_INVALID;
		}
	} else if (lwc_string_caseless_isequal(atkeyword->idata,
			c->strings[NAMESPACE], &match) == lwc_error_ok &&
			match) {
		if (c->state <= NAMESPACE_PERMITTED) {
			lwc_string *prefix = NULL;

			/* any0 = (IDENT ws)? (STRING | URI) ws */

			token = parserutils_vector_iterate(vector, &ctx);
			if (token == NULL)
				return CSS_INVALID;

			if (token->type == CSS_TOKEN_IDENT) {
				prefix = token->idata;

				consumeWhitespace(vector, &ctx);

				token = parserutils_vector_iterate(vector,
						&ctx);
			}

			if (token == NULL || (token->type != CSS_TOKEN_STRING &&
					token->type != CSS_TOKEN_URI)) {
				return CSS_INVALID;
			}

			consumeWhitespace(vector, &ctx);

			error = addNamespace(c, prefix, token->idata);
			if (error != CSS_OK)
				return error;

			c->state = NAMESPACE_PERMITTED;

			/* Namespaces are special, and do not generate rules */
			return CSS_OK;
		} else {
			return CSS_INVALID;
		}
	} else if (lwc_string_caseless_isequal(atkeyword->idata, c->strings[MEDIA],
			&match) == lwc_error_ok && match) {
		css_mq_query *media = NULL;

		/* any0 = media query */
		error = css__mq_parse_media_list(
				c->strings, vector, &ctx, &media);
		if (error != CSS_OK)
			return error;

		error = css__stylesheet_rule_create(c->sheet,
				CSS_RULE_MEDIA, &rule);
		if (error != CSS_OK) {
			css__mq_query_destroy(media);
			return error;
		}

		error = css__stylesheet_rule_set_media(c->sheet, rule, media);
		if (error != CSS_OK) {
			css__stylesheet_rule_destroy(c->sheet, rule);
			css__mq_query_destroy(media);
			return error;
		}

		error = css__stylesheet_add_rule(c->sheet, rule, NULL);
		if (error != CSS_OK) {
			css__stylesheet_rule_destroy(c->sheet, rule);
			return error;
		}

		/* Rule is now owned by the sheet,
		 * so no need to destroy it */

		c->state = HAD_RULE;
	} else if (lwc_string_caseless_isequal(atkeyword->idata,
			c->strings[FONT_FACE], &match) == lwc_error_ok &&
			match) {
		error = css__stylesheet_rule_create(c->sheet,
				CSS_RULE_FONT_FACE, &rule);
		if (error != CSS_OK)
			return error;

		consumeWhitespace(vector, &ctx);

		error = css__stylesheet_add_rule(c->sheet, rule, NULL);
		if (error != CSS_OK) {
			css__stylesheet_rule_destroy(c->sheet, rule);
			return error;
		}

		/* Rule is now owned by the sheet,
		 * so no need to destroy it */

		c->state = HAD_RULE;
	} else if (lwc_string_caseless_isequal(atkeyword->idata, c->strings[PAGE],
			&match) == lwc_error_ok && match) {
		const css_token *token;

		/* any0 = (':' IDENT)? ws */

		error = css__stylesheet_rule_create(c->sheet,
				CSS_RULE_PAGE, &rule);
		if (error != CSS_OK)
			return error;

		consumeWhitespace(vector, &ctx);

		token = parserutils_vector_peek(vector, ctx);
		if (token != NULL) {
			css_selector *sel = NULL;

			error = parseSelector(c, vector, &ctx, &sel);
			if (error != CSS_OK) {
				css__stylesheet_rule_destroy(c->sheet, rule);
				return error;
			}

			error = css__stylesheet_rule_set_page_selector(c->sheet,
					rule, sel);
			if (error != CSS_OK) {
				css__stylesheet_selector_destroy(c->sheet, sel);
				css__stylesheet_rule_destroy(c->sheet, rule);
				return error;
			}
		}

		error = css__stylesheet_add_rule(c->sheet, rule, NULL);
		if (error != CSS_OK) {
			css__stylesheet_rule_destroy(c->sheet, rule);
			return error;
		}

		/* Rule is now owned by the sheet,
		 * so no need to destroy it */

		c->state = HAD_RULE;
	} else if (lwc_string_caseless_isequal(atkeyword->idata,
			c->strings[PROPERTY], &match) == lwc_error_ok &&
			match) {
		css_property_def *prop_def;
		const css_token *token;

		/* any0 = IDENT ws   (the custom property name, e.g. --my-var) */
		prop_def = calloc(1, sizeof(css_property_def));
		if (prop_def == NULL)
			return CSS_NOMEM;

		prop_def->inherits = true; /* default per spec */

		consumeWhitespace(vector, &ctx);

		token = parserutils_vector_iterate(vector, &ctx);
		if (token == NULL || token->type != CSS_TOKEN_IDENT) {
			free(prop_def);
			return CSS_INVALID;
		}
		prop_def->name = lwc_string_ref(token->idata);

		error = css__stylesheet_rule_create(c->sheet,
				CSS_RULE_PROPERTY, &rule);
		if (error != CSS_OK) {
			lwc_string_unref(prop_def->name);
			free(prop_def);
			return error;
		}

		((css_rule_property *)rule)->prop_def = prop_def;

		error = css__stylesheet_add_rule(c->sheet, rule, NULL);
		if (error != CSS_OK) {
			lwc_string_unref(prop_def->name);
			free(prop_def);
			css__stylesheet_rule_destroy(c->sheet, rule);
			return error;
		}

		c->state = HAD_RULE;
	} else {
		return CSS_INVALID;
	}

	entry.data = rule;

	perror = parserutils_stack_push(c->context, (void *) &entry);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	return CSS_OK;
}

css_error handleEndAtRule(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry *entry;

	UNUSED(vector);

	assert(c != NULL);

	entry = parserutils_stack_get_current(c->context);
	if (entry == NULL || entry->type != CSS_PARSER_START_ATRULE)
		return CSS_INVALID;

	perror = parserutils_stack_pop(c->context, NULL);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	return CSS_OK;
}

css_error handleStartBlock(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry entry = { CSS_PARSER_START_BLOCK, NULL };
	context_entry *cur;

	UNUSED(vector);

	/* If the current item on the stack isn't a block,
	 * then clone its data field. This ensures that the relevant rule
	 * is available when parsing the block contents. */
	cur = parserutils_stack_get_current(c->context);
	if (cur != NULL && cur->type != CSS_PARSER_START_BLOCK)
		entry.data = cur->data;

	perror = parserutils_stack_push(c->context, (void *) &entry);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	return CSS_OK;
}

css_error handleEndBlock(css_language *c, const parserutils_vector *vector)
{
	parserutils_error perror;
	context_entry *entry;
	css_rule *rule;

	entry = parserutils_stack_get_current(c->context);
	if (entry == NULL || entry->type != CSS_PARSER_START_BLOCK)
		return CSS_INVALID;

	rule = entry->data;

	perror = parserutils_stack_pop(c->context, NULL);
	if (perror != PARSERUTILS_OK) {
		return css_error_from_parserutils_error(perror);
	}

	/* If the block we just popped off the stack was associated with a
	 * non-block stack entry, and that entry is not a top-level statement,
	 * then report the end of that entry, too. */
	if (rule != NULL && rule->ptype != CSS_RULE_PARENT_STYLESHEET) {
		if (rule->type == CSS_RULE_SELECTOR)
			return handleEndRuleset(c, vector);
	}

	return CSS_OK;
}

css_error handleBlockContent(css_language *c, const parserutils_vector *vector)
{
	context_entry *entry;
	css_rule *rule;

	/* Block content comprises either declarations (if the current block is
	 * associated with @page, @font-face or a selector), or rulesets (if the
	 * current block is associated with @media). */

	entry = parserutils_stack_get_current(c->context);
	if (entry == NULL || entry->data == NULL)
		return CSS_INVALID;

	rule = entry->data;
	if (rule == NULL || (rule->type != CSS_RULE_SELECTOR &&
			rule->type != CSS_RULE_PAGE &&
			rule->type != CSS_RULE_MEDIA &&
			rule->type != CSS_RULE_FONT_FACE &&
			rule->type != CSS_RULE_PROPERTY))
		return CSS_INVALID;

	if (rule->type == CSS_RULE_MEDIA) {
		/* Expect rulesets */
		return handleStartRuleset(c, vector);
	} else {
		/* Expect declarations */
		return handleDeclaration(c, vector);
	}

	return CSS_OK;
}

css_error handleEndBlockContent(css_language *c, const parserutils_vector *vector)
{
	context_entry *entry;
	parserutils_error perror;
	css_error ret;

	/* First we call handleBlockContent() to deal with any intermediate
	 * tokens we have left
	 */
	ret = handleBlockContent(c, vector);
	if (ret != CSS_OK) {
		return ret;
	}

	/* Our goal here is to ensure that the language parse stack is in the
	 * right state.  We've encountered the end of a BlockContent such as
	 * @media ... { ... }
	 * and we need to ensure that the language stack reflects the end of
	 * that block, not any unfinished business within it such as
	 * @media ... { d }
	 */

	entry = parserutils_stack_get_current(c->context);
	while (entry != NULL && entry->type != CSS_PARSER_START_BLOCK) {
		perror = parserutils_stack_pop(c->context, NULL);
		if (perror != PARSERUTILS_OK) {
			return css_error_from_parserutils_error(perror);
		}
		entry = parserutils_stack_get_current(c->context);
	}

	return CSS_OK;
}

css_error handleDeclaration(css_language *c, const parserutils_vector *vector)
{
	css_error error;
	const css_token *token, *ident;
	int ctx = 0;
	context_entry *entry;
	css_rule *rule;

	/* Locations where declarations are permitted:
	 *
	 * + In @page
	 * + In @font-face
	 * + In ruleset
	 */
	entry = parserutils_stack_get_current(c->context);
	if (entry == NULL || entry->data == NULL)
		return CSS_INVALID;

	rule = entry->data;
	if (rule == NULL || (rule->type != CSS_RULE_SELECTOR &&
				rule->type != CSS_RULE_PAGE &&
				rule->type != CSS_RULE_FONT_FACE &&
				rule->type != CSS_RULE_PROPERTY))
		return CSS_INVALID;

	/* Strip any leading whitespace (can happen if in nested block) */
	consumeWhitespace(vector, &ctx);

	/* IDENT ws ':' ws value
	 *
	 * In CSS 2.1, value is any1, so '{' or ATKEYWORD => parse error
	 */
	ident = parserutils_vector_iterate(vector, &ctx);
	if (ident == NULL || ident->type != CSS_TOKEN_IDENT)
		return CSS_INVALID;

	consumeWhitespace(vector, &ctx);

	token = parserutils_vector_iterate(vector, &ctx);
	if (token == NULL || tokenIsChar(token, ':') == false)
		return CSS_INVALID;

	consumeWhitespace(vector, &ctx);

	if (rule->type == CSS_RULE_FONT_FACE) {
		css_rule_font_face * ff_rule = (css_rule_font_face *) rule;
		error = css__parse_font_descriptor(
				c, ident, vector, &ctx, ff_rule);
	} else if (rule->type == CSS_RULE_PROPERTY) {
		/* Parse @property descriptors: syntax, inherits, initial-value */
		css_rule_property *prop_rule = (css_rule_property *) rule;
		css_property_def *def = prop_rule->prop_def;
		const char *id = lwc_string_data(ident->idata);
		size_t id_len = lwc_string_length(ident->idata);

		consumeWhitespace(vector, &ctx);

		if (id_len == 8 && strncasecmp(id, "inherits", 8) == 0) {
			/* "inherits: true | false" */
			const css_token *val;
			val = parserutils_vector_iterate(vector, &ctx);
			if (val != NULL && val->type == CSS_TOKEN_IDENT) {
				const char *vd = lwc_string_data(val->idata);
				size_t vl = lwc_string_length(val->idata);
				if (vl == 4 &&
					strncasecmp(vd, "true", 4) == 0) {
					def->inherits = true;
				} else if (vl == 5 &&
					strncasecmp(vd, "false", 5) == 0) {
					def->inherits = false;
				} else {
					return CSS_INVALID;
				}
			} else {
				return CSS_INVALID;
			}
			error = CSS_OK;
		} else if (id_len == 6 &&
				strncasecmp(id, "syntax", 6) == 0) {
			/* "syntax: '<type>'" */
			const css_token *val;
			val = parserutils_vector_iterate(vector, &ctx);
			if (val != NULL && val->type == CSS_TOKEN_STRING) {
				if (def->syntax != NULL)
					lwc_string_unref(def->syntax);
				def->syntax = lwc_string_ref(val->idata);
			} else {
				return CSS_INVALID;
			}
			error = CSS_OK;
		} else if (id_len == 13 &&
				strncasecmp(id, "initial-value", 13) == 0) {
			/* "initial-value: <any>" */
			const css_token *token;
			size_t val_len = 0;
			char *buf = NULL;

			consumeWhitespace(vector, &ctx);

			while ((token = parserutils_vector_peek(vector, ctx))
					!= NULL) {
				const char *data = lwc_string_data(
						token->idata);
				size_t len = lwc_string_length(
						token->idata);

				if (token->type == CSS_TOKEN_S) {
					if (buf == NULL ||
							buf[val_len - 1] != ' ') {
						char *tmp = realloc(buf,
							val_len + 2);
						if (tmp == NULL) {
							free(buf);
							return CSS_NOMEM;
						}
						buf = tmp;
						buf[val_len++] = ' ';
					}
				} else {
					char *tmp = realloc(buf,
						val_len + len + 1);
					if (tmp == NULL) {
						free(buf);
						return CSS_NOMEM;
					}
					buf = tmp;
					memcpy(buf + val_len, data, len);
					val_len += len;
				}
				parserutils_vector_iterate(vector, &ctx);
			}

			if (buf != NULL) {
				buf[val_len] = '\0';
				if (def->initial_value != NULL)
					free(def->initial_value);
				def->initial_value = buf;
				error = CSS_OK;
			} else {
				error = CSS_INVALID;
			}
		} else {
			error = CSS_INVALID;
		}
	} else {
		error = parseProperty(c, ident, vector, &ctx, rule);
	}
	if (error != CSS_OK)
		return error;

	return CSS_OK;
}

/******************************************************************************
 * At-rule parsing functions						      *
 ******************************************************************************/

/**
 * Add a namespace mapping
 *
 * \param c       Parsing context to add to
 * \param prefix  Namespace prefix, or NULL for default namespace
 * \param uri     Namespace URI
 * \return CSS_OK on success, CSS_NOMEM on memory exhaustion.
 */
css_error addNamespace(css_language *c, lwc_string *prefix, lwc_string *uri)
{
	if (prefix == NULL) {
		/* Replace default namespace */
		if (c->default_namespace != NULL)
			lwc_string_unref(c->default_namespace);

		/* Special case: if new namespace uri is "", use NULL */
		if (lwc_string_length(uri) == 0)
			c->default_namespace = NULL;
		else
			c->default_namespace = lwc_string_ref(uri);
	} else {
		/* Replace, or add mapping */
		bool match;
		uint32_t idx;

		for (idx = 0; idx < c->num_namespaces; idx++) {
			if (lwc_string_isequal(c->namespaces[idx].prefix,
					prefix, &match) == lwc_error_ok &&
					match)
				break;
		}

		if (idx == c->num_namespaces) {
			/* Not found, create a new mapping */
			css_namespace *ns = realloc(c->namespaces,
					sizeof(css_namespace) *
						(c->num_namespaces + 1));

			if (ns == NULL)
				return CSS_NOMEM;

			ns[idx].prefix = lwc_string_ref(prefix);
			ns[idx].uri = NULL;

			c->namespaces = ns;
			c->num_namespaces++;
		}

		/* Replace namespace URI */
		if (c->namespaces[idx].uri != NULL)
			lwc_string_unref(c->namespaces[idx].uri);

		/* Special case: if new namespace uri is "", use NULL */
		if (lwc_string_length(uri) == 0)
			c->namespaces[idx].uri = NULL;
		else
			c->namespaces[idx].uri = lwc_string_ref(uri);
	}

	return CSS_OK;
}

/**
 * Look up a namespace prefix
 *
 * \param c       Language parser context
 * \param prefix  Namespace prefix to find, or NULL for none
 * \param uri     Pointer to location to receive namespace URI
 * \return CSS_OK on success, CSS_INVALID if prefix is not found
 */
css_error lookupNamespace(css_language *c, lwc_string *prefix, lwc_string **uri)
{
	uint32_t idx;
	bool match;

	if (prefix == NULL) {
		*uri = NULL;
	} else {
		for (idx = 0; idx < c->num_namespaces; idx++) {
			if (lwc_string_isequal(c->namespaces[idx].prefix,
					prefix, &match) == lwc_error_ok &&
					match)
				break;
		}

		if (idx == c->num_namespaces)
			return CSS_INVALID;

		*uri = c->namespaces[idx].uri;
	}

	return CSS_OK;
}

/******************************************************************************
 * Selector list parsing functions					      *
 ******************************************************************************/

css_error parseClass(css_language *c, const parserutils_vector *vector,
		int *ctx, css_selector_detail *specific)
{
	css_qname qname;
	css_selector_detail_value detail_value;
	const css_token *token;

	/* class     -> '.' IDENT */
	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || tokenIsChar(token, '.') == false)
		return CSS_INVALID;

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || token->type != CSS_TOKEN_IDENT)
		return CSS_INVALID;

	detail_value.string = NULL;

	qname.ns = NULL;
	qname.name = token->idata;

	/* Ensure lwc insensitive string is available for class names */
	if (qname.name->insensitive == NULL &&
			lwc__intern_caseless_string(qname.name) != lwc_error_ok)
		return CSS_NOMEM;

	return css__stylesheet_selector_detail_init(c->sheet,
			CSS_SELECTOR_CLASS, &qname, detail_value,
			CSS_SELECTOR_DETAIL_VALUE_STRING, false, specific);
}

css_error parseAttrib(css_language *c, const parserutils_vector *vector,
		int *ctx, css_selector_detail *specific)
{
	css_qname qname;
	css_selector_detail_value detail_value;
	const css_token *token, *value = NULL;
	css_selector_type type = CSS_SELECTOR_ATTRIBUTE;
	css_error error;
	lwc_string *prefix = NULL;

	/* attrib    -> '[' ws namespace_prefix? IDENT ws [
	 *		       [ '=' |
	 *		         INCLUDES |
	 *		         DASHMATCH |
	 *		         PREFIXMATCH |
	 *		         SUFFIXMATCH |
	 *		         SUBSTRINGMATCH
	 *		       ] ws
	 *		       [ IDENT | STRING ] ws ]? ']'
	 * namespace_prefix -> [ IDENT | '*' ]? '|'
	 */
	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || tokenIsChar(token, '[') == false)
		return CSS_INVALID;

	consumeWhitespace(vector, ctx);

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || (token->type != CSS_TOKEN_IDENT &&
			tokenIsChar(token, '*') == false &&
			tokenIsChar(token, '|') == false))
		return CSS_INVALID;

	if (tokenIsChar(token, '|')) {
		token = parserutils_vector_iterate(vector, ctx);
	} else {
		const css_token *temp;

		temp = parserutils_vector_peek(vector, *ctx);
		if (temp != NULL && tokenIsChar(temp, '|')) {
			prefix = token->idata;

			parserutils_vector_iterate(vector, ctx);

			token = parserutils_vector_iterate(vector, ctx);
		}
	}

	if (token == NULL || token->type != CSS_TOKEN_IDENT)
		return CSS_INVALID;

	error = lookupNamespace(c, prefix, &qname.ns);
	if (error != CSS_OK)
		return error;

	qname.name = token->idata;

	consumeWhitespace(vector, ctx);

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL)
		return CSS_INVALID;

	if (tokenIsChar(token, ']') == false) {
		if (tokenIsChar(token, '='))
			type = CSS_SELECTOR_ATTRIBUTE_EQUAL;
		else if (token->type == CSS_TOKEN_INCLUDES)
			type = CSS_SELECTOR_ATTRIBUTE_INCLUDES;
		else if (token->type == CSS_TOKEN_DASHMATCH)
			type = CSS_SELECTOR_ATTRIBUTE_DASHMATCH;
		else if (token->type == CSS_TOKEN_PREFIXMATCH)
			type = CSS_SELECTOR_ATTRIBUTE_PREFIX;
		else if (token->type == CSS_TOKEN_SUFFIXMATCH)
			type = CSS_SELECTOR_ATTRIBUTE_SUFFIX;
		else if (token->type == CSS_TOKEN_SUBSTRINGMATCH)
			type = CSS_SELECTOR_ATTRIBUTE_SUBSTRING;
		else
			return CSS_INVALID;

		consumeWhitespace(vector, ctx);

		token = parserutils_vector_iterate(vector, ctx);
		if (token == NULL || (token->type != CSS_TOKEN_IDENT &&
				token->type != CSS_TOKEN_STRING))
			return CSS_INVALID;

		value = token;

		consumeWhitespace(vector, ctx);

		token = parserutils_vector_iterate(vector, ctx);
		if (token == NULL || tokenIsChar(token, ']') == false)
			return CSS_INVALID;
	}

	detail_value.string = value != NULL ? value->idata : NULL;

	return css__stylesheet_selector_detail_init(c->sheet, type,
			&qname, detail_value,
			CSS_SELECTOR_DETAIL_VALUE_STRING, false, specific);
}

css_error parseNth(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector_detail_value *value)
{
	const css_token *token;
	bool match;

	/* nth -> [ DIMENSION | IDENT ] ws [ [ CHAR ws ]? NUMBER ws ]?
	 *        (e.g. DIMENSION: 2n-1, 2n- 1, 2n -1, 2n - 1)
	 *        (e.g. IDENT: -n-1, -n- 1, -n -1, -n - 1)
	 *     -> NUMBER ws
	 *     -> IDENT(odd) ws
	 *     -> IDENT(even) ws
	 */

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || (token->type != CSS_TOKEN_IDENT &&
			token->type != CSS_TOKEN_NUMBER &&
			token->type != CSS_TOKEN_DIMENSION))
		return CSS_INVALID;

	if (token->type == CSS_TOKEN_IDENT &&
			lwc_string_caseless_isequal(token->idata,
				c->strings[ODD], &match) == lwc_error_ok &&
			match) {
		/* Odd */
		value->nth.a = 2;
		value->nth.b = 1;
	} else if (token->type == CSS_TOKEN_IDENT &&
			lwc_string_caseless_isequal(token->idata,
				c->strings[EVEN], &match) == lwc_error_ok &&
			match) {
		/* Even */
		value->nth.a = 2;
		value->nth.b = 0;
	} else if (token->type == CSS_TOKEN_NUMBER) {
		size_t consumed = 0;
		css_fixed val = 0;

		val = css__number_from_lwc_string(token->idata,
				true, &consumed);
		if (consumed != lwc_string_length(token->idata))
			return CSS_INVALID;

		value->nth.a = 0;
		value->nth.b = FIXTOINT(val);
	} else {
		/* [ DIMENSION | IDENT ] ws [ [ CHAR ws ]? NUMBER ws ]?
		 *
		 * (e.g. DIMENSION: 2n-1, 2n- 1, 2n -1, 2n - 1)
		 * (e.g. IDENT: n, -n-1, -n- 1, -n -1, -n - 1)
		 */
		size_t consumed = 0, len;
		const char *data;
		css_fixed a = 0, b = 0;
		int sign = 1;
		bool had_sign = false, had_b = false;

		len = lwc_string_length(token->idata);
		data = lwc_string_data(token->idata);

		/* Compute a */
		if (token->type == CSS_TOKEN_IDENT) {
			if (len < 2) {
				if (data[0] != 'n' && data[0] != 'N')
					return CSS_INVALID;

				/* n */
				a = INTTOFIX(1);

				data += 1;
				len -= 1;
			} else {
				if (data[0] != '-' ||
					(data[1] != 'n' && data[1] != 'N'))
					return CSS_INVALID;

				/* -n */
				a = INTTOFIX(-1);

				data += 2;
				len -= 2;
			}

			if (len > 0) {
				if (data[0] != '-')
					return CSS_INVALID;

				/* -n- */
				sign = -1;
				had_sign = true;

				if (len > 1) {
					/* Reject additional sign */
					if (data[1] == '-' || data[1] == '+')
						return CSS_INVALID;

					/* -n-b */
					b = css__number_from_string(
						(const uint8_t *) data + 1,
						len - 1,
						true,
						&consumed);
					if (consumed != len - 1)
						return CSS_INVALID;

					had_b = true;
				}
			}
		} else {
			/* 2n */
			a = css__number_from_lwc_string(token->idata,
					true, &consumed);
			if (consumed == 0 || (data[consumed] != 'n' &&
					data[consumed] != 'N'))
				return CSS_INVALID;

			if (len - (++consumed) > 0) {
				if (data[consumed] != '-')
					return CSS_INVALID;

				/* 2n- */
				sign = -1;
				had_sign = true;

				if (len - (++consumed) > 0) {
					size_t bstart;

					/* Reject additional sign */
					if (data[consumed] == '-' ||
							data[consumed] == '+')
						return CSS_INVALID;

					/* 2n-b */
					bstart = consumed;

					b = css__number_from_string(
						(const uint8_t *) data + bstart,
						len - bstart,
						true,
						&consumed);
					if (consumed != len - bstart)
						return CSS_INVALID;

					had_b = true;
				}
			}
		}

		if (had_b == false) {
			consumeWhitespace(vector, ctx);

			/* Look for optional b : [ [ CHAR ws ]? NUMBER ws ]? */
			token = parserutils_vector_peek(vector, *ctx);

			if (had_sign == false && token != NULL &&
					(tokenIsChar(token, '-') ||
					tokenIsChar(token, '+'))) {
				parserutils_vector_iterate(vector, ctx);

				had_sign = true;

				if (tokenIsChar(token, '-'))
					sign = -1;

				consumeWhitespace(vector, ctx);

				token = parserutils_vector_peek(vector, *ctx);
			}

			/* Expect NUMBER */
			if (token != NULL && token->type == CSS_TOKEN_NUMBER) {
				parserutils_vector_iterate(vector, ctx);

				/* If we've already seen a sign, ensure one
				 * does not occur at the start of this token
				 */
				if (had_sign && lwc_string_length(
						token->idata) > 0) {
					data = lwc_string_data(token->idata);

					if (data[0] == '-' || data[0] == '+')
						return CSS_INVALID;
				}

				b = css__number_from_lwc_string(token->idata,
						true, &consumed);
				if (consumed != lwc_string_length(token->idata))
					return CSS_INVALID;
			}
		}

		value->nth.a = FIXTOINT(a);
		value->nth.b = FIXTOINT(b) * sign;
	}

	consumeWhitespace(vector, ctx);

	return CSS_OK;
}

css_error parsePseudo(css_language *c, const parserutils_vector *vector,
		int *ctx, bool in_not, css_selector_detail *specific)
{
	static const struct
	{
		int index;
		css_selector_type type;
	} pseudo_lut[] = {
		{ FIRST_CHILD, CSS_SELECTOR_PSEUDO_CLASS },
		{ LINK, CSS_SELECTOR_PSEUDO_CLASS },
		{ VISITED, CSS_SELECTOR_PSEUDO_CLASS },
		{ HOVER, CSS_SELECTOR_PSEUDO_CLASS },
		{ ACTIVE, CSS_SELECTOR_PSEUDO_CLASS },
		{ FOCUS, CSS_SELECTOR_PSEUDO_CLASS },
		{ LANG, CSS_SELECTOR_PSEUDO_CLASS },
		{ LEFT, CSS_SELECTOR_PSEUDO_CLASS },
		{ RIGHT, CSS_SELECTOR_PSEUDO_CLASS },
		{ FIRST, CSS_SELECTOR_PSEUDO_CLASS },
		{ ROOT, CSS_SELECTOR_PSEUDO_CLASS },
		{ NTH_CHILD, CSS_SELECTOR_PSEUDO_CLASS },
		{ NTH_LAST_CHILD, CSS_SELECTOR_PSEUDO_CLASS },
		{ NTH_OF_TYPE, CSS_SELECTOR_PSEUDO_CLASS },
		{ NTH_LAST_OF_TYPE, CSS_SELECTOR_PSEUDO_CLASS },
		{ LAST_CHILD, CSS_SELECTOR_PSEUDO_CLASS },
		{ FIRST_OF_TYPE, CSS_SELECTOR_PSEUDO_CLASS },
		{ LAST_OF_TYPE, CSS_SELECTOR_PSEUDO_CLASS },
		{ ONLY_CHILD, CSS_SELECTOR_PSEUDO_CLASS },
		{ ONLY_OF_TYPE, CSS_SELECTOR_PSEUDO_CLASS },
		{ EMPTY, CSS_SELECTOR_PSEUDO_CLASS },
		{ TARGET, CSS_SELECTOR_PSEUDO_CLASS },
		{ ENABLED, CSS_SELECTOR_PSEUDO_CLASS },
		{ DISABLED, CSS_SELECTOR_PSEUDO_CLASS },
		{ CHECKED, CSS_SELECTOR_PSEUDO_CLASS },
		{ NOT, CSS_SELECTOR_PSEUDO_CLASS },

		{ FIRST_LINE, CSS_SELECTOR_PSEUDO_ELEMENT },
	{ FIRST_LETTER, CSS_SELECTOR_PSEUDO_ELEMENT },
	{ BEFORE, CSS_SELECTOR_PSEUDO_ELEMENT },
	{ AFTER, CSS_SELECTOR_PSEUDO_ELEMENT },
	{ WEBKIT_SLIDER_RUNNABLE_TRACK, CSS_SELECTOR_PSEUDO_ELEMENT },
	{ WEBKIT_SLIDER_THUMB, CSS_SELECTOR_PSEUDO_ELEMENT }
	};
	css_selector_detail_value detail_value;
	css_selector_detail_value_type value_type =
			CSS_SELECTOR_DETAIL_VALUE_STRING;
	css_qname qname;
	const css_token *token;
	bool match = false, require_element = false, negate = false;
	uint32_t lut_idx;
	css_selector_type type = CSS_SELECTOR_PSEUDO_CLASS;/* GCC's braindead */
	css_error error;

	/* pseudo    -> ':' ':'? [ IDENT | FUNCTION ws any1 ws ')' ] */

	detail_value.string = NULL;

	token = parserutils_vector_iterate(vector, ctx);
	if (token == NULL || tokenIsChar(token, ':') == false)
		return CSS_INVALID;

	/* Optional second colon before pseudo element names */
	token = parserutils_vector_iterate(vector, ctx);
	if (token != NULL && tokenIsChar(token, ':')) {
		/* If present, we require a pseudo element */
		require_element = true;

		/* Consume subsequent token */
		token = parserutils_vector_iterate(vector, ctx);
	}

	/* Expect IDENT or FUNCTION */
	if (token == NULL || (token->type != CSS_TOKEN_IDENT &&
			token->type != CSS_TOKEN_FUNCTION))
		return CSS_INVALID;

	qname.ns = NULL;
	qname.name = token->idata;

	/* Search lut for selector type */
	for (lut_idx = 0; lut_idx < N_ELEMENTS(pseudo_lut); lut_idx++) {
		if ((lwc_string_caseless_isequal(qname.name,
				c->strings[pseudo_lut[lut_idx].index],
				&match) == lwc_error_ok) && match) {
			type = pseudo_lut[lut_idx].type;
			break;
		}
	}

	/* Not found: invalid */
	if (lut_idx == N_ELEMENTS(pseudo_lut))
		return CSS_INVALID;

	/* Required a pseudo element, but didn't find one: invalid */
	if (require_element && type != CSS_SELECTOR_PSEUDO_ELEMENT)
		return CSS_INVALID;

	/* :not() and pseudo elements are not permitted in :not() */
	if (in_not && (type == CSS_SELECTOR_PSEUDO_ELEMENT ||
			pseudo_lut[lut_idx].index == NOT))
		return CSS_INVALID;

	if (token->type == CSS_TOKEN_FUNCTION) {
		int fun_type = pseudo_lut[lut_idx].index;

		consumeWhitespace(vector, ctx);

		if (fun_type == LANG) {
			/* IDENT */
			token = parserutils_vector_iterate(vector, ctx);
			if (token == NULL || token->type != CSS_TOKEN_IDENT)
				return CSS_INVALID;

			detail_value.string = token->idata;
			value_type = CSS_SELECTOR_DETAIL_VALUE_STRING;

			consumeWhitespace(vector, ctx);
		} else if (fun_type == NTH_CHILD ||
				fun_type == NTH_LAST_CHILD ||
				fun_type == NTH_OF_TYPE ||
				fun_type == NTH_LAST_OF_TYPE) {
			/* an + b */
			error = parseNth(c, vector, ctx, &detail_value);
			if (error != CSS_OK)
				return error;

			value_type = CSS_SELECTOR_DETAIL_VALUE_NTH;
		} else if (fun_type == NOT) {
			/* type_selector | specific */
			token = parserutils_vector_peek(vector, *ctx);
			if (token == NULL)
				return CSS_INVALID;

			if (token->type == CSS_TOKEN_IDENT ||
					tokenIsChar(token, '*') ||
					tokenIsChar(token, '|')) {
				/* Have type selector */
				error = parseTypeSelector(c, vector, ctx,
						&qname);
				if (error != CSS_OK)
					return error;

				type = CSS_SELECTOR_ELEMENT;

				/* Ensure lwc insensitive string is available
				 * for element names */
				if (qname.name->insensitive == NULL &&
						lwc__intern_caseless_string(
						qname.name) != lwc_error_ok)
					return CSS_NOMEM;

				detail_value.string = NULL;
				value_type = CSS_SELECTOR_DETAIL_VALUE_STRING;
			} else {
				/* specific */
				css_selector_detail det;

				error = parseSpecific(c, vector, ctx, true,
						&det);
				if (error != CSS_OK)
					return error;

				qname = det.qname;
				type = det.type;
				detail_value = det.value;
				value_type = det.value_type;
			}

			negate = true;

			consumeWhitespace(vector, ctx);
		}

		token = parserutils_vector_iterate(vector, ctx);
		if (token == NULL || tokenIsChar(token, ')') == false)
			return CSS_INVALID;
	}

	return css__stylesheet_selector_detail_init(c->sheet,
			type, &qname, detail_value, value_type,
			negate, specific);
}

css_error parseSpecific(css_language *c,
		const parserutils_vector *vector, int *ctx,
		bool in_not, css_selector_detail *specific)
{
	css_error error;
	const css_token *token;

	/* specific  -> [ HASH | class | attrib | pseudo ] */

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL)
		return CSS_INVALID;

	if (token->type == CSS_TOKEN_HASH) {
		css_qname qname;
		css_selector_detail_value detail_value;

		detail_value.string = NULL;

		qname.ns = NULL;
		qname.name = token->idata;

		/* Ensure lwc insensitive string is available for id names */
		if (qname.name->insensitive == NULL &&
				lwc__intern_caseless_string(
				qname.name) != lwc_error_ok)
			return CSS_NOMEM;

		error = css__stylesheet_selector_detail_init(c->sheet,
				CSS_SELECTOR_ID, &qname, detail_value,
				CSS_SELECTOR_DETAIL_VALUE_STRING, false,
				specific);
		if (error != CSS_OK)
			return error;

		parserutils_vector_iterate(vector, ctx);
	} else if (tokenIsChar(token, '.')) {
		error = parseClass(c, vector, ctx, specific);
		if (error != CSS_OK)
			return error;
	} else if (tokenIsChar(token, '[')) {
		error = parseAttrib(c, vector, ctx, specific);
		if (error != CSS_OK)
			return error;
	} else if (tokenIsChar(token, ':')) {
		error = parsePseudo(c, vector, ctx, in_not, specific);
		if (error != CSS_OK)
			return error;
	} else {
		return CSS_INVALID;
	}

	return CSS_OK;
}

css_error parseAppendSpecific(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **parent)
{
	css_error error;
	css_selector_detail specific;

	error = parseSpecific(c, vector, ctx, false, &specific);
	if (error != CSS_OK)
		return error;

	return css__stylesheet_selector_append_specific(c->sheet, parent,
			&specific);
}

css_error parseSelectorSpecifics(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **parent)
{
	css_error error;
	const css_token *token;

	/* specifics -> specific* */
	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
			token->type != CSS_TOKEN_S &&
			tokenIsChar(token, '+') == false &&
			tokenIsChar(token, '>') == false &&
			tokenIsChar(token, '~') == false &&
			tokenIsChar(token, ',') == false) {
		error = parseAppendSpecific(c, vector, ctx, parent);
		if (error != CSS_OK)
			return error;
	}

	return CSS_OK;
}

css_error parseTypeSelector(css_language *c, const parserutils_vector *vector,
		int *ctx, css_qname *qname)
{
	const css_token *token;
	css_error error;
	lwc_string *prefix = NULL;

	/* type_selector    -> namespace_prefix? element_name
	 * namespace_prefix -> [ IDENT | '*' ]? '|'
	 * element_name	    -> IDENT | '*'
	 */

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL)
		return CSS_INVALID;

	if (tokenIsChar(token, '|') == false) {
		prefix = token->idata;

		parserutils_vector_iterate(vector, ctx);

		token = parserutils_vector_peek(vector, *ctx);
	}

	if (token != NULL && tokenIsChar(token, '|')) {
		/* Have namespace prefix */
		parserutils_vector_iterate(vector, ctx);

		/* Expect element_name */
		token = parserutils_vector_iterate(vector, ctx);

		if (token == NULL || (token->type != CSS_TOKEN_IDENT &&
				tokenIsChar(token, '*') == false)) {
			return CSS_INVALID;
		}

		error = lookupNamespace(c, prefix, &qname->ns);
		if (error != CSS_OK)
			return error;

		qname->name = token->idata;
	} else {
		/* No namespace prefix */
		if (c->default_namespace == NULL) {
			qname->ns = c->strings[UNIVERSAL];
		} else {
			qname->ns = c->default_namespace;
		}

		qname->name = prefix;
	}

	/* Ensure lwc insensitive string is available for element names */
	if (qname->name->insensitive == NULL &&
			lwc__intern_caseless_string(
			qname->name) != lwc_error_ok)
		return CSS_NOMEM;

	return CSS_OK;
}

css_error parseSimpleSelector(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_selector **result)
{
	int orig_ctx = *ctx;
	css_error error;
	const css_token *token;
	css_selector *selector;
	css_qname qname;

	/* simple_selector  -> type_selector specifics
	 *		    -> specific specifics
	 */

	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL)
		return CSS_INVALID;

	if (token->type == CSS_TOKEN_IDENT || tokenIsChar(token, '*') ||
			tokenIsChar(token, '|')) {
		/* Have type selector */
		error = parseTypeSelector(c, vector, ctx, &qname);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}

		error = css__stylesheet_selector_create(c->sheet,
				&qname, &selector);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
	} else {
		/* Universal selector */
		if (c->default_namespace == NULL)
			qname.ns = c->strings[UNIVERSAL];
		else
			qname.ns = c->default_namespace;

		qname.name = c->strings[UNIVERSAL];

		error = css__stylesheet_selector_create(c->sheet,
				&qname, &selector);
		if (error != CSS_OK)
			return error;

		/* Ensure we have at least one specific selector */
		error = parseAppendSpecific(c, vector, ctx, &selector);
		if (error != CSS_OK) {
			css__stylesheet_selector_destroy(c->sheet, selector);
			return error;
		}
	}

	error = parseSelectorSpecifics(c, vector, ctx, &selector);
	if (error != CSS_OK) {
		css__stylesheet_selector_destroy(c->sheet, selector);
		return error;
	}

	*result = selector;

	return CSS_OK;
}

css_error parseCombinator(css_language *c, const parserutils_vector *vector,
		int *ctx, css_combinator *result)
{
	const css_token *token;
	css_combinator comb = CSS_COMBINATOR_NONE;

	/* combinator	   -> ws '+' ws | ws '>' ws | ws '~' ws | ws1 */

	UNUSED(c);

	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
		if (tokenIsChar(token, '+'))
			comb = CSS_COMBINATOR_SIBLING;
		else if (tokenIsChar(token, '>'))
			comb = CSS_COMBINATOR_PARENT;
		else if (tokenIsChar(token, '~'))
			comb = CSS_COMBINATOR_GENERIC_SIBLING;
		else if (token->type == CSS_TOKEN_S)
			comb = CSS_COMBINATOR_ANCESTOR;
		else
			break;

		parserutils_vector_iterate(vector, ctx);

		/* If we've seen a '+', '>', or '~', we're done. */
		if (comb != CSS_COMBINATOR_ANCESTOR)
			break;
	}

	/* No valid combinator found */
	if (comb == CSS_COMBINATOR_NONE)
		return CSS_INVALID;

	/* Consume any trailing whitespace */
	consumeWhitespace(vector, ctx);

	*result = comb;

	return CSS_OK;
}

css_error parseSelector(css_language *c, const parserutils_vector *vector,
		int *ctx, css_selector **result)
{
	css_error error;
	const css_token *token = NULL;
	css_selector *selector = NULL;

	/* selector -> simple_selector [ combinator simple_selector ]* ws
	 *
	 * Note, however, that, as combinator can be wholly whitespace,
	 * there's an ambiguity as to whether "ws" has been reached. We
	 * resolve this by attempting to extract a combinator, then
	 * recovering when we detect that we've reached the end of the
	 * selector.
	 */

	error = parseSimpleSelector(c, vector, ctx, &selector);
	if (error != CSS_OK)
		return error;
	*result = selector;

	while ((token = parserutils_vector_peek(vector, *ctx)) != NULL &&
			tokenIsChar(token, ',') == false) {
		css_combinator comb = CSS_COMBINATOR_NONE;
		css_selector *other = NULL;

		error = parseCombinator(c, vector, ctx, &comb);
		if (error != CSS_OK)
			return error;

		/* In the case of "html , body { ... }", the whitespace after
		 * "html" and "body" will be considered an ancestor combinator.
		 * This clearly is not the case, however. Therefore, as a
		 * special case, if we've got an ancestor combinator and there
		 * are no further tokens, or if the next token is a comma,
		 * we ignore the supposed combinator and continue. */
		if (comb == CSS_COMBINATOR_ANCESTOR &&
				((token = parserutils_vector_peek(vector,
					*ctx)) == NULL ||
				tokenIsChar(token, ',')))
			continue;

		error = parseSimpleSelector(c, vector, ctx, &other);
		if (error != CSS_OK)
			return error;

		*result = other;

		error = css__stylesheet_selector_combine(c->sheet,
				comb, selector, other);
		if (error != CSS_OK) {
			css__stylesheet_selector_destroy(c->sheet, selector);
			return error;
		}

		selector = other;
	}

	return CSS_OK;
}

/*
 * Skip tokens until we find a comma (',') or a block boundary ('{' or '}')
 * or reach the end of the token stream.
 * Returns true if a comma was found, false otherwise.
 */
static bool skip_to_next_comma(const parserutils_vector *vector, int *ctx)
{
    const css_token *token;
    while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
        if (tokenIsChar(token, ',') ||
                tokenIsChar(token, '{') ||
                tokenIsChar(token, '}'))
            return tokenIsChar(token, ',');
        parserutils_vector_iterate(vector, ctx);
    }
    return false;
}

css_error parseSelectorList(css_language *c, const parserutils_vector *vector,
		css_rule *rule)
{
	css_error error;
	const css_token *token = NULL;
	css_selector *selector = NULL;
	int ctx = 0;
	bool has_valid_selector = false;

	/* Strip any leading whitespace (can happen if in nested block) */
	consumeWhitespace(vector, &ctx);

	/* Parse all selectors: selector [ ',' ws selector ]* */

	for (;;) {
		token = parserutils_vector_peek(vector, ctx);
		if (token == NULL)
			break;

		/* Expect a comma separator before subsequent selectors */
		if (has_valid_selector) {
			if (tokenIsChar(token, ',') == false)
				break;
			/* Consume the comma */
			parserutils_vector_iterate(vector, &ctx);
			consumeWhitespace(vector, &ctx);
		}

		selector = NULL;
		error = parseSelector(c, vector, &ctx, &selector);
		if (error != CSS_OK) {
			if (selector != NULL)
				css__stylesheet_selector_destroy(c->sheet,
						selector);
			/* If the selector failed and we already have at
			 * least one valid selector, try to skip to next
			 * comma. If the first selector fails and there is
			 * no comma, the whole list is invalid. */
			if (skip_to_next_comma(vector, &ctx)) {
				parserutils_vector_iterate(vector, &ctx);
				consumeWhitespace(vector, &ctx);
				continue;
			}
			break;
		}

		error = css__stylesheet_rule_add_selector(c->sheet, rule,
				selector);
		if (error != CSS_OK) {
			css__stylesheet_selector_destroy(c->sheet, selector);
			return error;
		}
		has_valid_selector = true;
	}

	if (!has_valid_selector)
		return CSS_INVALID;

	return CSS_OK;
}

/******************************************************************************
 * Property parsing functions						      *
 ******************************************************************************/

css_error parseProperty(css_language *c, const css_token *property,
		const parserutils_vector *vector, int *ctx, css_rule *rule)
{
	css_error error;
	css_prop_handler handler = NULL;
	int i = 0;
	uint8_t flags = 0;
	css_style *style = NULL;
	const css_token *token;

	const char *propname = lwc_string_data(property->idata);
	if (propname != NULL && propname[0] == '-' && propname[1] == '-') {
		char *buf = NULL;
		size_t buf_len = 0;
		size_t buf_cap = 0;
		lwc_string *value = NULL;

		consumeWhitespace(vector, ctx);

		while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
			if (tokenIsChar(token, '!')) {
				break;
			}

			if (token->type != CSS_TOKEN_COMMENT) {
				size_t tlen = token->data.len;
				bool is_func = (token->type == CSS_TOKEN_FUNCTION);
				bool is_hash = (token->type == CSS_TOKEN_HASH);
				bool is_uri = (token->type == CSS_TOKEN_URI);
				bool is_pct = (token->type == CSS_TOKEN_PERCENTAGE);
				bool is_ws = (token->type == CSS_TOKEN_S);
				size_t required_extra;
				if (is_ws) {
					tlen = 0;
				}
				size_t extra = (is_func ? 1 : 0) + (is_hash ? 1 : 0) +
						(is_uri ? 7 : 0) + (is_pct ? 1 : 0) + (is_ws ? 1 : 0);
				if (tlen > 0 || extra > 0) {
					if (tlen > css__serialized_value_max ||
							extra + 1 > css__serialized_value_max - tlen) {
						free(buf);
						return CSS_NOMEM;
					}
					required_extra = tlen + extra + 1;
					error = css__ensure_serialized_value_buffer_capacity(
							&buf, &buf_cap, buf_len, required_extra);
					if (error != CSS_OK) {
						free(buf);
						return error;
					}
					if (is_hash) {
						buf[buf_len] = '#';
						buf_len++;
					} else if (is_uri) {
						memcpy(buf + buf_len, "url(\"", 5);
						buf_len += 5;
					}
					if (tlen > 0) {
						memcpy(buf + buf_len, token->data.data, tlen);
						buf_len += tlen;
					}
					if (is_ws) {
						buf[buf_len] = ' ';
						buf_len++;
					}
					if (is_func) {
						buf[buf_len] = '(';
						buf_len++;
					} else if (is_uri) {
						buf[buf_len] = '"';
						buf_len++;
						buf[buf_len] = ')';
						buf_len++;
					} else if (is_pct) {
						buf[buf_len] = '%';
						buf_len++;
					}
					buf[buf_len] = '\0';
				}
			}

			parserutils_vector_iterate(vector, ctx);
		}

		size_t start = 0;
		while (start < buf_len) {
			char ch = buf[start];
			if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f') {
				start++;
				continue;
			}
			break;
		}
		size_t end = buf_len;
		while (end > start) {
			char ch = buf[end - 1];
			if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f') {
				end--;
				continue;
			}
			break;
		}

		lwc_error lwc_err = lwc_intern_string((buf != NULL) ? (buf + start) : "",
				(end > start) ? (end - start) : 0, &value);
		free(buf);
		if (lwc_err != lwc_error_ok) {
			return css_error_from_lwc_error(lwc_err);
		}

		error = css__parse_important(c, vector, ctx, &flags);
		if (error != CSS_OK) {
			lwc_string_unref(value);
			return error;
		}

		consumeWhitespace(vector, ctx);
		token = parserutils_vector_iterate(vector, ctx);
		if (token != NULL) {
			lwc_string_unref(value);
			return CSS_INVALID;
		}

		error = css__stylesheet_rule_append_custom_property(c->sheet, rule,
				property->idata, value, flags != 0);
		lwc_string_unref(value);
		return error;
	}

	/* Find property index */
	/** \todo improve on this linear search */
	for (i = FIRST_PROP; i <= LAST_PROP; i++) {
		bool match = false;

		if (lwc_string_caseless_isequal(property->idata, c->strings[i],
				&match) == lwc_error_ok && match)
			break;
	}
	if (i == LAST_PROP + 1)
		return CSS_INVALID;

	{
		int var_ctx = *ctx;
		bool has_var = false;

		while ((token = parserutils_vector_peek(vector, var_ctx)) != NULL) {
			if (tokenIsChar(token, '!')) {
				break;
			}
			if (token->type == CSS_TOKEN_FUNCTION) {
				bool match = false;
				if (lwc_string_caseless_isequal(token->idata,
						c->strings[VAR], &match) == lwc_error_ok && match) {
					has_var = true;
					break;
				}
				if (lwc_string_caseless_isequal(token->idata,
						c->strings[LIBCSS_ENV], &match) == lwc_error_ok && match) {
					has_var = true;
					break;
				}
			}
			var_ctx++;
		}

		if (has_var) {
			{
				/* Value contains var() — capture entire value as string */
				char *buf = NULL;
				size_t buf_len = 0;
				size_t buf_cap = 0;
				lwc_string *value = NULL;

				while ((token = parserutils_vector_peek(vector, *ctx)) != NULL) {
					if (tokenIsChar(token, '!')) {
						break;
					}

					if (token->type != CSS_TOKEN_COMMENT) {
						size_t tlen = token->data.len;
						/* FUNCTION tokens don't include '(' in data */
						bool is_func = (token->type == CSS_TOKEN_FUNCTION);
						bool is_hash = (token->type == CSS_TOKEN_HASH);
						bool is_uri = (token->type == CSS_TOKEN_URI);
						bool is_pct = (token->type == CSS_TOKEN_PERCENTAGE);
						bool is_ws = (token->type == CSS_TOKEN_S);
						size_t required_extra;
						if (is_ws) {
							tlen = 0;
						}
						size_t extra = (is_func ? 1 : 0) + (is_hash ? 1 : 0) +
								(is_uri ? 7 : 0) + (is_pct ? 1 : 0) + (is_ws ? 1 : 0);
						if (tlen > 0 || extra > 0) {
							if (tlen > css__serialized_value_max ||
									extra + 1 > css__serialized_value_max - tlen) {
								free(buf);
								return CSS_NOMEM;
							}
							required_extra = tlen + extra + 1;
							error = css__ensure_serialized_value_buffer_capacity(
									&buf, &buf_cap, buf_len, required_extra);
							if (error != CSS_OK) {
								free(buf);
								return error;
							}
							if (is_hash) {
								buf[buf_len] = '#';
								buf_len++;
							} else if (is_uri) {
								memcpy(buf + buf_len, "url(\"", 5);
								buf_len += 5;
							}
							if (tlen > 0) {
								memcpy(buf + buf_len, token->data.data, tlen);
								buf_len += tlen;
							}
							if (is_ws) {
								buf[buf_len] = ' ';
								buf_len++;
							}
							if (is_func) {
								buf[buf_len] = '(';
								buf_len++;
							} else if (is_uri) {
								buf[buf_len] = '"';
								buf_len++;
								buf[buf_len] = ')';
								buf_len++;
							} else if (is_pct) {
								buf[buf_len] = '%';
								buf_len++;
							}
							buf[buf_len] = '\0';
						}
					}

					parserutils_vector_iterate(vector, ctx);
				}

				/* Trim whitespace */
				size_t start = 0;
				while (start < buf_len) {
					char ch = buf[start];
					if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f') {
						start++;
						continue;
					}
					break;
				}
				size_t end = buf_len;
				while (end > start) {
					char ch = buf[end - 1];
					if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f') {
						end--;
						continue;
					}
					break;
				}

				lwc_error lwc_err = lwc_intern_string(
						(buf != NULL) ? (buf + start) : "",
						(end > start) ? (end - start) : 0, &value);
				free(buf);
				if (lwc_err != lwc_error_ok) {
					return css_error_from_lwc_error(lwc_err);
				}

				/* Parse !important */
				error = css__parse_important(c, vector, ctx, &flags);
				if (error != CSS_OK) {
					lwc_string_unref(value);
					return error;
				}

				/* Ensure no trailing tokens */
				consumeWhitespace(vector, ctx);
				token = parserutils_vector_iterate(vector, ctx);
				if (token != NULL) {
					lwc_string_unref(value);
					return CSS_INVALID;
				}

				error = css__stylesheet_rule_append_var_ref(c->sheet, rule,
						property->idata, value, propstring_to_css_prop[i - FIRST_PROP], flags != 0);
					lwc_string_unref(value);
					return error;
			}
		}
	}

	/* Get handler */
	handler = property_handlers[i - FIRST_PROP];
	assert(handler != NULL);

	/* allocate style */
	error = css__stylesheet_style_create(c->sheet, &style);
	if (error != CSS_OK)
		return error;

	assert (style != NULL);

	/* Call the handler */
	error = handler(c, vector, ctx, style);
	if (error != CSS_OK) {
		css__stylesheet_style_destroy(style);
		return error;
	}

	/* Determine if this declaration is important or not */
	error = css__parse_important(c, vector, ctx, &flags);
	if (error != CSS_OK) {
		css__stylesheet_style_destroy(style);
		return error;
	}

	/* Ensure that we've exhausted all the input */
	consumeWhitespace(vector, ctx);
	token = parserutils_vector_iterate(vector, ctx);
	if (token != NULL) {
		/* Trailing junk, so discard declaration */
                css__stylesheet_style_destroy(style);
		return CSS_INVALID;
	}

	/* If it's important, then mark the style appropriately */
	if (flags != 0)
		css__make_style_important(style);

	/* Append style to rule */
	error = css__stylesheet_rule_append_style(c->sheet, rule, style);
	if (error != CSS_OK) {
                css__stylesheet_style_destroy(style);
		return error;
	}

	/* Style owned or destroyed by stylesheet, so forget about it */

	return CSS_OK;
}

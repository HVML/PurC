/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2023 Beijing FMSoft Technologies Co., Ltd.
 */

#include <assert.h>
#include <string.h>
#include <stdlib.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

/**
 * Parse CSS custom property (variable) declaration stub.
 *
 * CSS custom properties (--name: value) are handled directly in
 * language.c before reaching this handler. This stub exists only
 * so that the CUSTOM_PROPERTY enum slot in property_handlers[] is
 * filled.  The function should never actually be called for valid
 * CSS; if it is, treat the declaration as invalid.
 */
css_error css__parse_custom_property(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	(void)c;
	(void)vector;
	(void)ctx;
	(void)result;
	/* Custom properties are intercepted earlier in language.c */
	return CSS_INVALID;
}

/**
 * Parse var() function reference.
 *
 * var(--custom-prop [, fallback]) references a CSS custom property.
 * This function is used when "var" appears as a property name in a
 * rule block, which is not valid CSS — the name "var" is reserved.
 * Real var() usage appears inside property *values*, not as a
 * property name, and is handled in the value-parsing helpers.
 *
 * If somehow called as a property-name handler, treat as invalid.
 */
css_error css__parse_var_function(css_language *c,
		const parserutils_vector *vector, int *ctx,
		css_style *result)
{
	(void)c;
	(void)vector;
	(void)ctx;
	(void)result;
	/* "var" is not a valid CSS property name */
	return CSS_INVALID;
}

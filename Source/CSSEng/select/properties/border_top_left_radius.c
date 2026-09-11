/*
 * This file is part of CSSEng.
 * Licensed under the MIT License,
 *          http://www.opensource.org/licenses/mit-license.php
 * Copyright (C) 2021 ~ 2023 Beijing FMSoft Technologies Co., Ltd.
 */


#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"

#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error css__cascade_border_top_left_radius(uint32_t opv, css_style *style,
		css_select_state *state)
{
	uint8_t type = CSS_BORDER_TOP_LEFT_RADIUS_INHERIT;
	css_fixed x=0,y=0; uint32_t xu=UNIT_PX,yu=UNIT_PX;
	if (!isInherit(opv) && getValue(opv)==BORDER_TOP_LEFT_RADIUS_SET) {
		type=CSS_BORDER_TOP_LEFT_RADIUS_SET;
		x=*((css_fixed*)style->bytecode); advance_bytecode(style,sizeof(x));
		xu=*((uint32_t*)style->bytecode); advance_bytecode(style,sizeof(xu));
		y=*((css_fixed*)style->bytecode); advance_bytecode(style,sizeof(y));
		yu=*((uint32_t*)style->bytecode); advance_bytecode(style,sizeof(yu));
	}
	if (css__outranks_existing(getOpcode(opv),isImportant(opv),state,isInherit(opv))) {
		xu=css__to_css_unit(xu); yu=css__to_css_unit(yu);
		if (xu==CSS_UNIT_CALC) x=css__cascade_transfer_calc(style,state,opv,x);
		if (yu==CSS_UNIT_CALC) y=css__cascade_transfer_calc(style,state,opv,y);
		return set_border_top_left_radius(state->computed,type,x,xu,y,yu);
	} return CSS_OK;
}

css_error css__set_border_top_left_radius_from_hint(const css_hint *hint,
		css_computed_style *style)
{
	return set_border_top_left_radius(style, hint->status,
			hint->data.length.value, hint->data.length.unit,
			hint->data.length.value, hint->data.length.unit);
}

css_error css__initial_border_top_left_radius(css_select_state *state)
{
	return set_border_top_left_radius(state->computed, CSS_BORDER_TOP_LEFT_RADIUS_AUTO, 0, CSS_UNIT_PX, 0, CSS_UNIT_PX);
}

css_error css__compose_border_top_left_radius(const css_computed_style *parent,
		const css_computed_style *child,
		css_computed_style *result)
{
	css_fixed x=0,y=0; css_unit xu=CSS_UNIT_PX,yu=CSS_UNIT_PX;
	uint8_t type = get_border_top_left_radius(child,&x,&xu,&y,&yu);

	if (type == CSS_BORDER_TOP_LEFT_RADIUS_INHERIT) {
		type = get_border_top_left_radius(parent,&x,&xu,&y,&yu);
	}

	return set_border_top_left_radius(result,type,x,xu,y,yu);
}

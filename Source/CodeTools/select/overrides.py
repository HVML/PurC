# This file is part of CSS Engine.
# Licensed under the MIT License,
# http://www.opensource.org/licenses/mit-license.php
# Copyright 2017 Lucas Neves <lcneves@gmail.com>
# Copyright (C) 2022 Beijing FMSoft Technologies Co., Ltd.

overrides = {
    'get': {},
    'set': {},
    'properties': {}
}

overrides['get']['transform'] = '''\
static inline uint32_t get_transform_count(const css_computed_style *style)
{
    return style->transform_count;
}

static inline const css_transform_function *get_transform_items(
        const css_computed_style *style)
{
    return style->transforms;
}

static inline uint8_t get_transform(const css_computed_style *style,
        const css_transform_function **items, uint32_t *count)
{
    uint32_t bits = (style->i.bits[TRANSFORM_INDEX] & TRANSFORM_MASK) >>
            TRANSFORM_SHIFT;
    if (items != NULL) *items = style->transforms;
    if (count != NULL) *count = style->transform_count;
    return (uint8_t)bits;
}'''

overrides['set']['transform'] = '''\
static inline css_error set_transform(css_computed_style *style, uint8_t type,
        uint32_t count, css_transform_function *items)
{
    css_transform_function *old = style->transforms;
    uint32_t *bits = &style->i.bits[TRANSFORM_INDEX];
    *bits = (*bits & ~TRANSFORM_MASK) |
            (((uint32_t)type << TRANSFORM_SHIFT) & TRANSFORM_MASK);
    style->transform_count = items != NULL ? count : 0;
    style->transforms = items;
    if (old != NULL && old != items) free(old);
    return CSS_OK;
}'''

overrides['get']['filter'] = '''\
static inline uint8_t get_filter(const css_computed_style *style,
        const css_computed_filter_list **list)
{
    uint32_t bits = (style->i.bits[FILTER_INDEX] & FILTER_MASK) >>
            FILTER_SHIFT;
    if (list != NULL) {
        *list = style->filter_properties;
    }
    return (uint8_t)bits;
}'''

overrides['set']['filter'] = '''\
static inline css_error set_filter(css_computed_style *style, uint8_t type,
        css_computed_filter_list *list)
{
    uint32_t *bits = &style->i.bits[FILTER_INDEX];
    *bits = (*bits & ~FILTER_MASK) |
            (((uint32_t)type << FILTER_SHIFT) & FILTER_MASK);
    style->filter_properties = list;
    return CSS_OK;
}'''

overrides['get']['clip'] = '''\
static inline uint8_t get_clip(
		const css_computed_style *style,
		css_computed_clip_rect *rect)
{
	uint32_t bits = style->i.bits[CLIP_INDEX];
	bits &= CLIP_MASK;
	bits >>= CLIP_SHIFT;

	/*
	26bits: tt tttr rrrr bbbb blll llTR BLyy:
	units: top | right | bottom | left
	opcodes: top | right | bottom | left | type
	*/

	if ((bits & 0x3) == CSS_CLIP_RECT) {
		rect->left_auto = (bits & 0x4);
		rect->bottom_auto = (bits & 0x8);
		rect->right_auto = (bits & 0x10);
		rect->top_auto = (bits & 0x20);

		rect->top = style->i.clip_a;
		rect->tunit = bits & 0x3e00000 >> 21;

		rect->right = style->i.clip_b;
		rect->runit = bits & 0x1f0000 >> 16;

		rect->bottom = style->i.clip_c;
		rect->bunit = (bits & 0xf800) >> 11;

		rect->left = style->i.clip_d;
		rect->lunit = (bits & 0x7c0) >> 6;
	}

	return (bits & 0x3);
}'''

overrides['set']['clip'] = '''\
static inline css_error set_clip(
		css_computed_style *style, uint8_t type,
		css_computed_clip_rect *rect)
{
	uint32_t *bits;

	bits = &style->i.bits[CLIP_INDEX];

	/*
	26bits: tt tttr rrrr bbbb blll llTR BLyy:
	units: top | right | bottom | left
	opcodes: top | right | bottom | left | type
	*/
	*bits = (*bits & ~CLIP_MASK) |
			((type & 0x3) << CLIP_SHIFT);

	if (type == CSS_CLIP_RECT) {
		*bits |= (((rect->top_auto ? 0x20 : 0) |
				(rect->right_auto ? 0x10 : 0) |
				(rect->bottom_auto ? 0x8 : 0) |
				(rect->left_auto ? 0x4 : 0)) << CLIP_SHIFT);

		*bits |= (((rect->tunit << 5) | rect->runit)
				<< (CLIP_SHIFT + 16));

		*bits |= (((rect->bunit << 5) | rect->lunit)
				<< (CLIP_SHIFT + 6));

		style->i.clip_a = rect->top;
		style->i.clip_b = rect->right;
		style->i.clip_c = rect->bottom;
		style->i.clip_d = rect->left;
	}

	return CSS_OK;
}'''

overrides['get']['line_height'] = '''\
static inline uint8_t get_line_height(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{
	uint32_t bits = style->i.bits[LINE_HEIGHT_INDEX];
	bits &= LINE_HEIGHT_MASK;
	bits >>= LINE_HEIGHT_SHIFT;

	/* 7bits: uuuuutt : units | type */
	if ((bits & 0x3) == CSS_LINE_HEIGHT_NUMBER ||
			(bits & 0x3) == CSS_LINE_HEIGHT_DIMENSION) {
		*length = style->i.line_height;
	}

	if ((bits & 0x3) == CSS_LINE_HEIGHT_DIMENSION) {
		*unit = bits >> 2;
	}

	return (bits & 0x3);
}'''

overrides['set']['content'] = '''\
static inline css_error set_content(
		css_computed_style *style, uint8_t type,
		css_computed_content_item *content)
{
	uint32_t *bits;
	css_computed_content_item *oldcontent;
	css_computed_content_item *c;

	/* 2bits: type */
	bits = &style->i.bits[CONTENT_INDEX];
	oldcontent = style->content;

	*bits = (*bits & ~CONTENT_MASK) |
			((type & 0x3) << CONTENT_SHIFT);

	for (c = content; c != NULL &&
			c->type != CSS_COMPUTED_CONTENT_NONE; c++) {
		switch (c->type) {
		case CSS_COMPUTED_CONTENT_STRING:
			c->data.string = lwc_string_ref(c->data.string);
			break;
		case CSS_COMPUTED_CONTENT_URI:
			c->data.uri = lwc_string_ref(c->data.uri);
			break;
		case CSS_COMPUTED_CONTENT_ATTR:
			c->data.attr = lwc_string_ref(c->data.attr);
			break;
		case CSS_COMPUTED_CONTENT_COUNTER:
			c->data.counter.name =
				lwc_string_ref(c->data.counter.name);
			break;
		case CSS_COMPUTED_CONTENT_COUNTERS:
			c->data.counters.name =
				lwc_string_ref(c->data.counters.name);
			c->data.counters.sep =
				lwc_string_ref(c->data.counters.sep);
			break;
		default:
			break;
		}
	}

	style->content = content;

	/* Free existing array */
	if (oldcontent != NULL) {
		for (c = oldcontent;
				c->type != CSS_COMPUTED_CONTENT_NONE; c++) {
			switch (c->type) {
			case CSS_COMPUTED_CONTENT_STRING:
				lwc_string_unref(c->data.string);
				break;
			case CSS_COMPUTED_CONTENT_URI:
				lwc_string_unref(c->data.uri);
				break;
			case CSS_COMPUTED_CONTENT_ATTR:
				lwc_string_unref(c->data.attr);
				break;
			case CSS_COMPUTED_CONTENT_COUNTER:
				lwc_string_unref(c->data.counter.name);
				break;
			case CSS_COMPUTED_CONTENT_COUNTERS:
				lwc_string_unref(c->data.counters.name);
				lwc_string_unref(c->data.counters.sep);
				break;
			default:
				break;
			}
		}

		if (oldcontent != content)
			free(oldcontent);
	}

	return CSS_OK;
}'''

get_side = '''\
static inline uint8_t get_{0}(
		const css_computed_style *style,
		css_fixed *length, css_unit *unit)
{{
	uint32_t bits = style->i.bits[{1}_INDEX];
	bits &= {1}_MASK;
	bits >>= {1}_SHIFT;

	/* 7bits: uuuuutt : units | type */
	if ((bits & 0x3) == CSS_{1}_SET) {{
		*length = style->i.{0};
		*unit = bits >> 2;
	}}

	return (bits & 0x3);
}}
static inline uint8_t get_{0}_bits(
		const css_computed_style *style)
{{
	uint32_t bits = style->i.bits[{1}_INDEX];
	bits &= {1}_MASK;
	bits >>= {1}_SHIFT;

	/* 7bits: uuuuutt : units | type */
	return bits;
}}'''
overrides['get']['top'] = get_side.format('top', 'TOP')
overrides['get']['right'] = get_side.format('right', 'RIGHT')
overrides['get']['bottom'] = get_side.format('bottom', 'BOTTOM')
overrides['get']['left'] = get_side.format('left', 'LEFT')
overrides['get']['grid_template_columns'] = '''\
static inline uint8_t get_grid_template_columns(const css_computed_style *style, int32_t *size,
    css_fixed **values, css_unit **units)
{
    *size = style->i.grid_template_columns_size;
    *values = NULL;
    *units = NULL;
    if (*size > 0)
    {
        css_fixed* v = (css_fixed*) malloc(*size * sizeof(css_fixed));
        css_unit* u = (css_unit*) malloc(*size * sizeof(css_unit));
        if (v == NULL || u == NULL)
        {
            free(v);
            free(u);
            *size = 0;
            return style->i.grid_template_columns_type;
        }
        for (int32_t i = 0; i < *size; i++)
        {
            v[i] = style->i.grid_template_columns[i];
            u[i] = style->i.grid_template_columns_unit[i];
        }
        *values = v;
        *units = u;
    }
	return style->i.grid_template_columns_type;
}'''

overrides['set']['grid_template_columns'] = '''\
static inline css_error set_grid_template_columns(css_computed_style *style, uint8_t type, int32_t size, css_fixed *values,
		css_unit *units)
{
    if (size == 0 || values == NULL || units == NULL)
    {
        free(style->i.grid_template_columns);
        free(style->i.grid_template_columns_unit);
        style->i.grid_template_columns = NULL;
        style->i.grid_template_columns_unit = NULL;
        style->i.grid_template_columns_size = 0;
        style->i.grid_template_columns_type = type;
        return CSS_OK;
    }

    css_fixed *new_values = (css_fixed*) malloc(size * sizeof(css_fixed));
    css_unit *new_units = (css_unit*) malloc(size * sizeof(css_unit));
    if (new_values == NULL || new_units == NULL)
    {
        free(new_values);
        free(new_units);
        return CSS_NOMEM;
    }
    for (int32_t i = 0; i < size; i++)
    {
        new_values[i] = values[i];
        new_units[i] = units[i];
    }
	free(style->i.grid_template_columns);
	free(style->i.grid_template_columns_unit);
	style->i.grid_template_columns = new_values;
	style->i.grid_template_columns_unit = new_units;
	style->i.grid_template_columns_size = size;
	style->i.grid_template_columns_type = type;
	return CSS_OK;
}'''

overrides['get']['grid_template_rows'] = '''\
static inline uint8_t get_grid_template_rows(const css_computed_style *style, int32_t *size,
    css_fixed **values, css_unit **units)
{
    *size = style->i.grid_template_rows_size;
    *values = NULL;
    *units = NULL;
    if (*size > 0)
    {
        css_fixed* v = (css_fixed*) malloc(*size * sizeof(css_fixed));
        css_unit* u = (css_unit*) malloc(*size * sizeof(css_unit));
        if (v == NULL || u == NULL)
        {
            free(v);
            free(u);
            *size = 0;
            return style->i.grid_template_rows_type;
        }
        for (int32_t i = 0; i < *size; i++)
        {
            v[i] = style->i.grid_template_rows[i];
            u[i] = style->i.grid_template_rows_unit[i];
        }
        *values = v;
        *units = u;
    }
	return style->i.grid_template_rows_type;
}'''

overrides['set']['grid_template_rows'] = '''\
static inline css_error set_grid_template_rows(css_computed_style *style, uint8_t type, int32_t size, css_fixed *values,
		css_unit *units)
{
    if (size == 0 || values == NULL || units == NULL)
    {
        free(style->i.grid_template_rows);
        free(style->i.grid_template_rows_unit);
        style->i.grid_template_rows = NULL;
        style->i.grid_template_rows_unit = NULL;
        style->i.grid_template_rows_size = 0;
        style->i.grid_template_rows_type = type;
        return CSS_OK;
    }

    css_fixed *new_values = (css_fixed*) malloc(size * sizeof(css_fixed));
    css_unit *new_units = (css_unit*) malloc(size * sizeof(css_unit));
    if (new_values == NULL || new_units == NULL)
    {
        free(new_values);
        free(new_units);
        return CSS_NOMEM;
    }
    for (int32_t i = 0; i < size; i++)
    {
        new_values[i] = values[i];
        new_units[i] = units[i];
    }
	free(style->i.grid_template_rows);
	free(style->i.grid_template_rows_unit);
	style->i.grid_template_rows = new_values;
	style->i.grid_template_rows_unit = new_units;
	style->i.grid_template_rows_size = size;
	style->i.grid_template_rows_type = type;
	return CSS_OK;
}'''

overrides['get']['text_shadow'] = '''\
static inline uint8_t get_text_shadow(const css_computed_style *style)
{
        uint32_t bits = style->i.bits[TEXT_SHADOW_INDEX];
        bits &= TEXT_SHADOW_MASK;
        bits >>= TEXT_SHADOW_SHIFT;
        
        /* 5bits: ttttt : type */
        return (bits & 0x1f);
}'''


overrides['set']['text_shadow'] = '''\
static inline css_error set_text_shadow(css_computed_style *style, uint8_t type,
        css_computed_text_shadow_list *list)
{
        uint32_t *bits;
        
        bits = &style->i.bits[TEXT_SHADOW_INDEX];
        
        /* 5bits: ttttt : type */
        *bits = (*bits & ~TEXT_SHADOW_MASK) | (((uint32_t)type & 0x1f) <<
                        TEXT_SHADOW_SHIFT);

        css_computed_text_shadow_list *old = style->text_shadows;
        style->text_shadows = list;
        if (old != NULL && old != list) free(old);
        
        return CSS_OK;
}'''

radius_corners = {
    'border_top_left_radius': ('BORDER_TOP_LEFT_RADIUS', 0),
    'border_top_right_radius': ('BORDER_TOP_RIGHT_RADIUS', 1),
    'border_bottom_right_radius': ('BORDER_BOTTOM_RIGHT_RADIUS', 2),
    'border_bottom_left_radius': ('BORDER_BOTTOM_LEFT_RADIUS', 3),
}

for radius_name, (radius_upper, radius_index) in radius_corners.items():
    overrides['get'][radius_name] = '''\
static inline uint8_t get_{name}(const css_computed_style *style,
        css_fixed *x, css_unit *x_unit, css_fixed *y, css_unit *y_unit)
{{
    uint32_t bits = (style->i.bits[{upper}_INDEX] & {upper}_MASK) >>
            {upper}_SHIFT;
    const css_computed_corner_radius *corner = style->border_radii != NULL ?
            &style->border_radii->corners[{index}] : NULL;
    if (x) *x = corner ? corner->x : 0;
    if (x_unit) *x_unit = corner ? corner->x_unit : CSS_UNIT_PX;
    if (y) *y = corner ? corner->y : 0;
    if (y_unit) *y_unit = corner ? corner->y_unit : CSS_UNIT_PX;
    return (uint8_t) bits;
}}'''.format(name=radius_name, upper=radius_upper, index=radius_index)

    overrides['set'][radius_name] = '''\
static inline css_error set_{name}(css_computed_style *style, uint8_t type,
        css_fixed x, css_unit x_unit, css_fixed y, css_unit y_unit)
{{
    uint32_t *bits = &style->i.bits[{upper}_INDEX];
    *bits = (*bits & ~{upper}_MASK) |
            (((uint32_t) type << {upper}_SHIFT) & {upper}_MASK);
    if (type == CSS_{upper}_SET && (x != 0 || y != 0 ||
            x_unit == CSS_UNIT_CALC || y_unit == CSS_UNIT_CALC)) {{
        if (style->border_radii == NULL) {{
            style->border_radii = calloc(1, sizeof(*style->border_radii));
            if (style->border_radii == NULL) return CSS_NOMEM;
        }}
        style->border_radii->corners[{index}].x = x;
        style->border_radii->corners[{index}].x_unit = x_unit;
        style->border_radii->corners[{index}].y = y;
        style->border_radii->corners[{index}].y_unit = y_unit;
    }} else if (style->border_radii != NULL) {{
        memset(&style->border_radii->corners[{index}], 0,
                sizeof(style->border_radii->corners[{index}]));
        style->border_radii->corners[{index}].x_unit = CSS_UNIT_PX;
        style->border_radii->corners[{index}].y_unit = CSS_UNIT_PX;
        bool any = false;
        for (uint32_t i = 0; i < 4; i++) {{
            const css_computed_corner_radius *c = &style->border_radii->corners[i];
            if (c->x != 0 || c->y != 0 || c->x_unit == CSS_UNIT_CALC ||
                    c->y_unit == CSS_UNIT_CALC) {{ any = true; break; }}
        }}
        if (!any) {{ free(style->border_radii); style->border_radii = NULL; }}
    }}
    return CSS_OK;
}}'''.format(name=radius_name, upper=radius_upper, index=radius_index)

overrides['get']['box_shadow'] = '''\
static inline uint32_t get_box_shadow_count(const css_computed_style *style)
{
    return style->box_shadow_count;
}

static inline const css_computed_box_shadow_item *get_box_shadow_items(
        const css_computed_style *style)
{
    return style->box_shadow;
}

static inline uint8_t get_box_shadow(const css_computed_style *style,
        css_fixed* box_shadow_offset_x, css_unit* box_shadow_offset_x_unit,
        css_fixed* box_shadow_offset_y, css_unit* box_shadow_offset_y_unit,
        css_fixed* box_shadow_blur, css_unit* box_shadow_blur_unit,
        css_fixed* box_shadow_spread, css_unit* box_shadow_spread_unit,
        css_color* box_shadow_color)
{
    uint32_t bits = style->i.bits[BOX_SHADOW_INDEX];
    bits &= BOX_SHADOW_MASK;
    bits >>= BOX_SHADOW_SHIFT;

    if (style->box_shadow != NULL && style->box_shadow_count > 0) {
        const css_computed_box_shadow_item *it = &style->box_shadow[0];
        if (box_shadow_offset_x) *box_shadow_offset_x = it->offset_x;
        if (box_shadow_offset_x_unit) *box_shadow_offset_x_unit = it->offset_x_unit;
        if (box_shadow_offset_y) *box_shadow_offset_y = it->offset_y;
        if (box_shadow_offset_y_unit) *box_shadow_offset_y_unit = it->offset_y_unit;
        if (box_shadow_blur) *box_shadow_blur = it->blur;
        if (box_shadow_blur_unit) *box_shadow_blur_unit = it->blur_unit;
        if (box_shadow_spread) *box_shadow_spread = it->spread;
        if (box_shadow_spread_unit) *box_shadow_spread_unit = it->spread_unit;
        if (box_shadow_color) *box_shadow_color = it->color;
    } else {
        if (box_shadow_offset_x) *box_shadow_offset_x = 0;
        if (box_shadow_offset_x_unit) *box_shadow_offset_x_unit = CSS_UNIT_PX;
        if (box_shadow_offset_y) *box_shadow_offset_y = 0;
        if (box_shadow_offset_y_unit) *box_shadow_offset_y_unit = CSS_UNIT_PX;
        if (box_shadow_blur) *box_shadow_blur = 0;
        if (box_shadow_blur_unit) *box_shadow_blur_unit = CSS_UNIT_PX;
        if (box_shadow_spread) *box_shadow_spread = 0;
        if (box_shadow_spread_unit) *box_shadow_spread_unit = CSS_UNIT_PX;
        if (box_shadow_color) *box_shadow_color = 0;
    }

    return (uint8_t) bits;
}'''

overrides['set']['box_shadow'] = '''\
static inline css_error set_box_shadow(css_computed_style *style, uint8_t type,
        uint32_t count, css_computed_box_shadow_item *items)
{
    uint32_t *bits;
    css_computed_box_shadow_item *old_items;

    bits = &style->i.bits[BOX_SHADOW_INDEX];
    old_items = style->box_shadow;

    *bits = (*bits & ~BOX_SHADOW_MASK) |
            (((uint32_t) type << BOX_SHADOW_SHIFT) & BOX_SHADOW_MASK);

    style->box_shadow_count = (items != NULL) ? count : 0;
    style->box_shadow = items;

    if (old_items != NULL && old_items != items) {
        free(old_items);
    }

    return CSS_OK;
}'''

overrides['get']['border_image_repeat'] = '''\
static inline uint8_t get_border_image_repeat(const css_computed_style *style,
        uint8_t *horizontal, uint8_t *vertical)
{
    uint32_t bits = style->i.bits[BORDER_IMAGE_REPEAT_INDEX];
    bits &= BORDER_IMAGE_REPEAT_MASK;
    bits >>= BORDER_IMAGE_REPEAT_SHIFT;

    if ((bits & 0x1) == CSS_BORDER_IMAGE_REPEAT_SET) {
        if (horizontal) *horizontal = (uint8_t) ((bits >> 1) & 0x3);
        if (vertical) *vertical = (uint8_t) ((bits >> 3) & 0x3);
    } else {
        if (horizontal) *horizontal = CSS_BORDER_IMAGE_REPEAT_STRETCH;
        if (vertical) *vertical = CSS_BORDER_IMAGE_REPEAT_STRETCH;
    }

    return (uint8_t) (bits & 0x1);
}'''

overrides['set']['border_image_repeat'] = '''\
static inline css_error set_border_image_repeat(css_computed_style *style,
        uint8_t type, uint8_t horizontal, uint8_t vertical)
{
    uint32_t *bits = &style->i.bits[BORDER_IMAGE_REPEAT_INDEX];
    uint32_t packed = ((uint32_t) type & 0x1);

    if (type == CSS_BORDER_IMAGE_REPEAT_SET) {
        packed |= (((uint32_t) horizontal & 0x3) << 1);
        packed |= (((uint32_t) vertical & 0x3) << 3);
    }

    *bits = (*bits & ~BORDER_IMAGE_REPEAT_MASK) |
            ((packed << BORDER_IMAGE_REPEAT_SHIFT) & BORDER_IMAGE_REPEAT_MASK);
    return CSS_OK;
}'''

overrides['get']['border_image_slice'] = '''\
static inline uint8_t get_border_image_slice(const css_computed_style *style,
        css_computed_border_image_slice_data *slice)
{
    uint32_t bits = style->i.bits[BORDER_IMAGE_SLICE_INDEX];
    bits &= BORDER_IMAGE_SLICE_MASK;
    bits >>= BORDER_IMAGE_SLICE_SHIFT;

    if (slice != NULL) {
        slice->fill = style->i.border_image_slice_fill != 0;
        for (int i = 0; i < 4; i++) {
            slice->values[i].type = style->i.border_image_slice_types[i];
            slice->values[i].value = style->i.border_image_slice_values[i];
            slice->values[i].unit = style->i.border_image_slice_units[i];
        }
    }

    return (uint8_t) (bits & 0x1);
}'''

overrides['set']['border_image_slice'] = '''\
static inline css_error set_border_image_slice(css_computed_style *style,
        uint8_t type, const css_computed_border_image_slice_data *slice)
{
    uint32_t *bits = &style->i.bits[BORDER_IMAGE_SLICE_INDEX];

    *bits = (*bits & ~BORDER_IMAGE_SLICE_MASK) |
            ((((uint32_t) type & 0x1) << BORDER_IMAGE_SLICE_SHIFT) &
             BORDER_IMAGE_SLICE_MASK);

    style->i.border_image_slice_fill = 0;
    for (int i = 0; i < 4; i++) {
        style->i.border_image_slice_types[i] = 0;
        style->i.border_image_slice_values[i] = 0;
        style->i.border_image_slice_units[i] = CSS_UNIT_PX;
    }

    if (type == CSS_BORDER_IMAGE_SLICE_SET && slice != NULL) {
        style->i.border_image_slice_fill = slice->fill ? 1 : 0;
        for (int i = 0; i < 4; i++) {
            style->i.border_image_slice_types[i] = slice->values[i].type;
            style->i.border_image_slice_values[i] = slice->values[i].value;
            style->i.border_image_slice_units[i] = slice->values[i].unit;
        }
    }

    return CSS_OK;
}'''

overrides['get']['border_image_width'] = '''\
static inline uint8_t get_border_image_width(const css_computed_style *style,
        css_computed_border_image_width_data *width)
{
    uint32_t bits = style->i.bits[BORDER_IMAGE_WIDTH_INDEX];
    bits &= BORDER_IMAGE_WIDTH_MASK;
    bits >>= BORDER_IMAGE_WIDTH_SHIFT;

    if (width != NULL) {
        for (int i = 0; i < 4; i++) {
            width->values[i].type = style->i.border_image_width_types[i];
            width->values[i].value = style->i.border_image_width_values[i];
            width->values[i].unit = style->i.border_image_width_units[i];
        }
    }

    return (uint8_t) (bits & 0x1);
}'''

overrides['set']['border_image_width'] = '''\
static inline css_error set_border_image_width(css_computed_style *style,
        uint8_t type, const css_computed_border_image_width_data *width)
{
    uint32_t *bits = &style->i.bits[BORDER_IMAGE_WIDTH_INDEX];

    *bits = (*bits & ~BORDER_IMAGE_WIDTH_MASK) |
            ((((uint32_t) type & 0x1) << BORDER_IMAGE_WIDTH_SHIFT) &
             BORDER_IMAGE_WIDTH_MASK);

    for (int i = 0; i < 4; i++) {
        style->i.border_image_width_types[i] = 0;
        style->i.border_image_width_values[i] = 0;
        style->i.border_image_width_units[i] = CSS_UNIT_PX;
    }

    if (type == CSS_BORDER_IMAGE_WIDTH_SET && width != NULL) {
        for (int i = 0; i < 4; i++) {
            style->i.border_image_width_types[i] = width->values[i].type;
            style->i.border_image_width_values[i] = width->values[i].value;
            style->i.border_image_width_units[i] = width->values[i].unit;
        }
    }

    return CSS_OK;
}'''

overrides['get']['border_image_outset'] = '''\
static inline uint8_t get_border_image_outset(const css_computed_style *style,
        css_computed_border_image_outset_data *outset)
{
    uint32_t bits = style->i.bits[BORDER_IMAGE_OUTSET_INDEX];
    bits &= BORDER_IMAGE_OUTSET_MASK;
    bits >>= BORDER_IMAGE_OUTSET_SHIFT;

    if (outset != NULL) {
        for (int i = 0; i < 4; i++) {
            outset->values[i].type = style->i.border_image_outset_types[i];
            outset->values[i].value = style->i.border_image_outset_values[i];
            outset->values[i].unit = style->i.border_image_outset_units[i];
        }
    }

    return (uint8_t) (bits & 0x1);
}'''

overrides['set']['border_image_outset'] = '''\
static inline css_error set_border_image_outset(css_computed_style *style,
        uint8_t type, const css_computed_border_image_outset_data *outset)
{
    uint32_t *bits = &style->i.bits[BORDER_IMAGE_OUTSET_INDEX];

    *bits = (*bits & ~BORDER_IMAGE_OUTSET_MASK) |
            ((((uint32_t) type & 0x1) << BORDER_IMAGE_OUTSET_SHIFT) &
             BORDER_IMAGE_OUTSET_MASK);

    for (int i = 0; i < 4; i++) {
        style->i.border_image_outset_types[i] = 0;
        style->i.border_image_outset_values[i] = 0;
        style->i.border_image_outset_units[i] = CSS_UNIT_PX;
    }

    if (type == CSS_BORDER_IMAGE_OUTSET_SET && outset != NULL) {
        for (int i = 0; i < 4; i++) {
            style->i.border_image_outset_types[i] = outset->values[i].type;
            style->i.border_image_outset_values[i] = outset->values[i].value;
            style->i.border_image_outset_units[i] = outset->values[i].unit;
        }
    }

    return CSS_OK;
}'''

overrides['get']['stroke_dasharray'] = '''\
static inline uint8_t get_stroke_dasharray(const css_computed_style *style, int32_t *size,
    css_fixed **values, css_unit **units)
{
    uint32_t bits = style->i.bits[STROKE_DASHARRAY_INDEX];
    bits &= STROKE_DASHARRAY_MASK;
    bits >>= STROKE_DASHARRAY_SHIFT;

    *size = style->i.stroke_dasharray_size;
    *values = NULL;
    *units = NULL;
    if (*size > 0)
    {
        css_fixed* v = (css_fixed*) malloc(*size * sizeof(css_fixed));
        css_unit* u = (css_unit*) malloc(*size * sizeof(css_unit));
        if (v == NULL || u == NULL)
        {
            free(v);
            free(u);
            *size = 0;
            return (bits & 0x3);
        }
        for (int32_t i = 0; i < *size; i++)
        {
            v[i] = style->i.stroke_dasharray[i];
            u[i] = style->i.stroke_dasharray_unit[i];
        }
        *values = v;
        *units = u;
    }

    /* 2bits: tt : type */
    return (bits & 0x3);
}'''

overrides['set']['stroke_dasharray'] = '''\
static inline css_error set_stroke_dasharray(css_computed_style *style, uint8_t type, int32_t size, css_fixed *values,
                css_unit *units)
{
    uint32_t *bits;

    bits = &style->i.bits[STROKE_DASHARRAY_INDEX];

    if (size == 0 || values == NULL || units == NULL)
    {
        free(style->i.stroke_dasharray);
        free(style->i.stroke_dasharray_unit);
        style->i.stroke_dasharray = NULL;
        style->i.stroke_dasharray_unit = NULL;
        style->i.stroke_dasharray_size = 0;
        *bits = (*bits & ~STROKE_DASHARRAY_MASK) |
                (((uint32_t)type & 0x3) << STROKE_DASHARRAY_SHIFT);
        return CSS_OK;
    }

    css_fixed *new_values = (css_fixed*) malloc(size * sizeof(css_fixed));
    css_unit *new_units = (css_unit*) malloc(size * sizeof(css_unit));
    if (new_values == NULL || new_units == NULL)
    {
        free(new_values);
        free(new_units);
        return CSS_NOMEM;
    }
    for (int32_t i = 0; i < size; i++)
    {
        new_values[i] = values[i];
        new_units[i] = units[i];
    }
    free(style->i.stroke_dasharray);
    free(style->i.stroke_dasharray_unit);
    style->i.stroke_dasharray = new_values;
    style->i.stroke_dasharray_unit = new_units;
    style->i.stroke_dasharray_size = size;
    *bits = (*bits & ~STROKE_DASHARRAY_MASK) |
            (((uint32_t)type & 0x3) << STROKE_DASHARRAY_SHIFT);
    return CSS_OK;
}'''


overrides['get']['fill'] = '''\
static inline uint8_t get_fill(const css_computed_style *style, lwc_string
        **string, css_color *color)
{
    uint32_t bits = style->i.bits[FILL_INDEX];
    bits &= FILL_MASK;
    bits >>= FILL_SHIFT;

    /* 3bits: ttt : type */
    *string = style->i.fill;
    *color = style->i.fill_color;

    return (bits & 0x7);
}'''

overrides['set']['fill'] = '''\
static inline css_error set_fill(css_computed_style *style, uint8_t type,
        lwc_string *string, css_color color)
{
    uint32_t *bits;

    bits = &style->i.bits[FILL_INDEX];

    /* 3bits: ttt : type */
    *bits = (*bits & ~FILL_MASK) | (((uint32_t)type & 0x7) << FILL_SHIFT);

    lwc_string *old_string = style->i.fill;

    if (string != NULL) {
        style->i.fill = lwc_string_ref(string);
    } else {
        style->i.fill = NULL;
    }

    if (old_string != NULL)
        lwc_string_unref(old_string);

    style->i.fill_color = color;

    return CSS_OK;
}'''

overrides['get']['stroke'] = '''\
static inline uint8_t get_stroke(const css_computed_style *style, lwc_string
        **string, css_color *color)
{
    uint32_t bits = style->i.bits[STROKE_INDEX];
    bits &= STROKE_MASK;
    bits >>= STROKE_SHIFT;

    /* 3bits: ttt : type */
    *string = style->i.stroke;
    *color = style->i.stroke_color;

    return (bits & 0x7);
}'''

overrides['set']['stroke'] = '''\
static inline css_error set_stroke(css_computed_style *style, uint8_t type,
        lwc_string *string, css_color color)
{
    uint32_t *bits;

    bits = &style->i.bits[STROKE_INDEX];

    /* 3bits: ttt : type */
    *bits = (*bits & ~STROKE_MASK) | (((uint32_t)type & 0x7) << STROKE_SHIFT);

    lwc_string *old_string = style->i.stroke;

    if (string != NULL) {
        style->i.stroke = lwc_string_ref(string);
    } else {
        style->i.stroke = NULL;
    }

    if (old_string != NULL)
        lwc_string_unref(old_string);

    style->i.stroke_color = color;

    return CSS_OK;
}'''

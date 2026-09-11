#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csseng.h"
#include "utils/utils.h"
#include "testutils.h"

static css_error resolve_url(void *pw,
		const char *base, lwc_string *rel, lwc_string **abs)
{
	UNUSED(pw);
	UNUSED(base);
	*abs = lwc_string_ref(rel);
	return CSS_OK;
}

static css_stylesheet *make_sheet(const char *css_text)
{
	css_stylesheet_params params;
	css_stylesheet *sheet = NULL;

	params.params_version = CSS_STYLESHEET_PARAMS_VERSION_1;
	params.level = CSS_LEVEL_3;
	params.charset = "UTF-8";
	params.url = "inline";
	params.title = NULL;
	params.allow_quirks = false;
	params.inline_style = false;
	params.resolve = resolve_url;
	params.resolve_pw = NULL;
	params.import = NULL;
	params.import_pw = NULL;
	params.color = NULL;
	params.color_pw = NULL;
	params.font = NULL;
	params.font_pw = NULL;

	assert(css_stylesheet_create(&params, &sheet) == CSS_OK);
	assert(sheet != NULL);

	size_t len = strlen(css_text);
	css_error err = css_stylesheet_append_data(sheet,
			(const uint8_t *) css_text, len);
	assert(err == CSS_OK || err == CSS_NEEDDATA);
	assert(css_stylesheet_data_done(sheet) == CSS_OK);

	return sheet;
}

typedef struct test_node {
	lwc_string *name;
	void *node_data;
} test_node;

static css_error sel_node_name(void *pw, void *node, css_qname *qname)
{
	UNUSED(pw);
	test_node *n = (test_node *) node;
	qname->name = lwc_string_ref(n->name);
	return CSS_OK;
}

static css_error sel_node_classes(void *pw, void *n,
		lwc_string ***classes, uint32_t *n_classes)
{
	UNUSED(pw);
	UNUSED(n);
	*classes = NULL;
	*n_classes = 0;
	return CSS_OK;
}

static css_error sel_node_id(void *pw, void *node, lwc_string **id)
{
	UNUSED(pw);
	UNUSED(node);
	*id = NULL;
	return CSS_OK;
}

static css_error sel_named_ancestor_node(void *pw, void *node,
		const css_qname *qname, void **ancestor)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	*ancestor = NULL;
	return CSS_OK;
}

static css_error sel_named_parent_node(void *pw, void *node,
		const css_qname *qname, void **parent)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	*parent = NULL;
	return CSS_OK;
}

static css_error sel_named_sibling_node(void *pw, void *node,
		const css_qname *qname, void **sibling)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	*sibling = NULL;
	return CSS_OK;
}

static css_error sel_named_generic_sibling_node(void *pw, void *node,
		const css_qname *qname, void **sibling)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	*sibling = NULL;
	return CSS_OK;
}

static css_error sel_parent_node(void *pw, void *node, void **parent)
{
	UNUSED(pw);
	UNUSED(node);
	*parent = NULL;
	return CSS_OK;
}

static css_error sel_sibling_node(void *pw, void *node, void **sibling)
{
	UNUSED(pw);
	UNUSED(node);
	*sibling = NULL;
	return CSS_OK;
}

static css_error sel_node_has_name(void *pw, void *node,
		const css_qname *qname, bool *match)
{
	UNUSED(pw);
	test_node *n = (test_node *) node;
	lwc_string_caseless_isequal(n->name, qname->name, match);
	return CSS_OK;
}

static css_error sel_node_has_class(void *pw, void *node,
		lwc_string *name, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(name);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_id(void *pw, void *node,
		lwc_string *name, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(name);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute(void *pw, void *node,
		const css_qname *qname, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute_equal(void *pw, void *node,
		const css_qname *qname, lwc_string *value, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	UNUSED(value);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute_dashmatch(void *pw, void *node,
		const css_qname *qname, lwc_string *value, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	UNUSED(value);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute_includes(void *pw, void *node,
		const css_qname *qname, lwc_string *value, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	UNUSED(value);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute_prefix(void *pw, void *node,
		const css_qname *qname, lwc_string *value, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	UNUSED(value);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute_suffix(void *pw, void *node,
		const css_qname *qname, lwc_string *value, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	UNUSED(value);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_has_attribute_substring(void *pw, void *node,
		const css_qname *qname, lwc_string *value, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(qname);
	UNUSED(value);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_root(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_count_siblings(void *pw, void *node,
		bool same_name, bool after, int32_t *count)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(same_name);
	UNUSED(after);
	*count = 0;
	return CSS_OK;
}

static css_error sel_node_is_empty(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_link(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_visited(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_hover(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_active(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_focus(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_enabled(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_disabled(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_checked(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_target(void *pw, void *node, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_is_lang(void *pw, void *node,
		lwc_string *lang, bool *match)
{
	UNUSED(pw);
	UNUSED(node);
	UNUSED(lang);
	*match = false;
	return CSS_OK;
}

static css_error sel_node_presentational_hint(void *pw, void *node,
		uint32_t *nhints, css_hint **hints)
{
	UNUSED(pw);
	UNUSED(node);
	*nhints = 0;
	*hints = NULL;
	return CSS_OK;
}

static css_error sel_ua_default_for_property(void *pw, uint32_t property,
		css_hint *hint)
{
	UNUSED(pw);

	if (property == CSS_PROP_COLOR) {
		hint->data.color = 0xff000000;
		hint->status = CSS_COLOR_COLOR;
	} else if (property == CSS_PROP_FONT_FAMILY) {
		hint->data.strings = NULL;
		hint->status = CSS_FONT_FAMILY_SANS_SERIF;
	} else if (property == CSS_PROP_QUOTES) {
		hint->data.strings = NULL;
		hint->status = CSS_QUOTES_NONE;
	} else if (property == CSS_PROP_VOICE_FAMILY) {
		hint->data.strings = NULL;
		hint->status = 0;
	} else if (property == CSS_PROP_BACKGROUND_COLOR ||
			property == CSS_PROP_FOIL_COLOR_PRIMARY ||
			property == CSS_PROP_FOIL_COLOR_SECONDARY ||
			property == CSS_PROP_FOIL_COLOR_INFO ||
			property == CSS_PROP_FOIL_COLOR_WARNING ||
			property == CSS_PROP_FOIL_COLOR_DANGER ||
			property == CSS_PROP_FOIL_COLOR_SUCCESS ||
			property == CSS_PROP_STOP_COLOR ||
			property == CSS_PROP_FLOOD_COLOR) {
		hint->data.color = 0x00000000;
		hint->status = CSS_COLOR_COLOR;
	} else if (property == CSS_PROP_BORDER_TOP_COLOR ||
			property == CSS_PROP_BORDER_RIGHT_COLOR ||
			property == CSS_PROP_BORDER_BOTTOM_COLOR ||
			property == CSS_PROP_BORDER_LEFT_COLOR ||
			property == CSS_PROP_COLUMN_RULE_COLOR) {
		hint->data.color = 0xff000000;
		hint->status = CSS_BORDER_COLOR_COLOR;
	} else {
		return CSS_INVALID;
	}

	return CSS_OK;
}

static css_error sel_compute_font_size(void *pw, const css_hint *parent,
		css_hint *size)
{
	UNUSED(pw);
	static css_hint_length sizes[] = {
		{ FLTTOFIX(6.75), CSS_UNIT_PT },
		{ FLTTOFIX(7.50), CSS_UNIT_PT },
		{ FLTTOFIX(9.75), CSS_UNIT_PT },
		{ FLTTOFIX(12.0), CSS_UNIT_PT },
		{ FLTTOFIX(13.5), CSS_UNIT_PT },
		{ FLTTOFIX(18.0), CSS_UNIT_PT },
		{ FLTTOFIX(24.0), CSS_UNIT_PT }
	};
	const css_hint_length *parent_size;

	if (parent == NULL) {
		parent_size = &sizes[CSS_FONT_SIZE_MEDIUM - 1];
	} else {
		assert(parent->status == CSS_FONT_SIZE_DIMENSION);
		assert(parent->data.length.unit != CSS_UNIT_EM);
		assert(parent->data.length.unit != CSS_UNIT_EX);
		parent_size = &parent->data.length;
	}

	assert(size->status != CSS_FONT_SIZE_INHERIT);

	if (size->status < CSS_FONT_SIZE_LARGER) {
		size->data.length = sizes[size->status - 1];
	} else if (size->status == CSS_FONT_SIZE_LARGER) {
		size->data.length.value = FMUL(parent_size->value, FLTTOFIX(1.2));
		size->data.length.unit = parent_size->unit;
	} else if (size->status == CSS_FONT_SIZE_SMALLER) {
		size->data.length.value = FDIV(parent_size->value, FLTTOFIX(1.2));
		size->data.length.unit = parent_size->unit;
	} else if (size->data.length.unit == CSS_UNIT_EM ||
			size->data.length.unit == CSS_UNIT_EX) {
		size->data.length.value =
				FMUL(size->data.length.value, parent_size->value);
		if (size->data.length.unit == CSS_UNIT_EX) {
			size->data.length.value =
					FMUL(size->data.length.value, FLTTOFIX(0.6));
		}
		size->data.length.unit = parent_size->unit;
	} else if (size->data.length.unit == CSS_UNIT_PCT) {
		size->data.length.value = FDIV(
				FMUL(size->data.length.value, parent_size->value),
				FLTTOFIX(100));
		size->data.length.unit = parent_size->unit;
	}

	size->status = CSS_FONT_SIZE_DIMENSION;
	return CSS_OK;
}

static css_error sel_set_node_data(void *pw, void *n, void *node_data)
{
	UNUSED(pw);
	test_node *node = (test_node *) n;
	node->node_data = node_data;
	return CSS_OK;
}

static css_error sel_get_node_data(void *pw, void *n, void **node_data)
{
	UNUSED(pw);
	test_node *node = (test_node *) n;
	*node_data = node->node_data;
	return CSS_OK;
}

static css_select_handler g_handler = {
	CSS_SELECT_HANDLER_VERSION_1,
	sel_node_name,
	sel_node_classes,
	sel_node_id,
	sel_named_ancestor_node,
	sel_named_parent_node,
	sel_named_sibling_node,
	sel_named_generic_sibling_node,
	sel_parent_node,
	sel_sibling_node,
	sel_node_has_name,
	sel_node_has_class,
	sel_node_has_id,
	sel_node_has_attribute,
	sel_node_has_attribute_equal,
	sel_node_has_attribute_dashmatch,
	sel_node_has_attribute_includes,
	sel_node_has_attribute_prefix,
	sel_node_has_attribute_suffix,
	sel_node_has_attribute_substring,
	sel_node_is_root,
	sel_node_count_siblings,
	sel_node_is_empty,
	sel_node_is_link,
	sel_node_is_visited,
	sel_node_is_hover,
	sel_node_is_active,
	sel_node_is_focus,
	sel_node_is_enabled,
	sel_node_is_disabled,
	sel_node_is_checked,
	sel_node_is_target,
	sel_node_is_lang,
	sel_node_presentational_hint,
	sel_ua_default_for_property,
	sel_compute_font_size,
	sel_set_node_data,
	sel_get_node_data
};

static css_select_results *select_div(css_select_ctx *ctx, test_node *node)
{
	css_select_results *results = NULL;
	css_media media;
	css_error err;

	media.type = CSS_MEDIA_SCREEN;
	err = css_select_style(ctx, node, &media, NULL, &g_handler, NULL, &results);
	if (err != CSS_OK) {
		printf("css_select_style failed: %d\n", err);
		return NULL;
	}

	return results;
}

#define SELECT_DIV(ctx_)                                                    \
	test_node node_inst = { NULL, NULL };                                   \
	lwc_intern_string("div", 3, &node_inst.name);                           \
	css_select_results *results = select_div((ctx_), &node_inst);           \
	assert(results != NULL);                                                \
	const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE]

#define CLEANUP_DIV()                                                       \
	do {                                                                    \
		css_select_results_destroy(results);                                \
		if (node_inst.node_data != NULL) {                                  \
			css_node_data_handler(&g_handler, CSS_NODE_DELETED,             \
					NULL, &node_inst, NULL, node_inst.node_data);           \
			node_inst.node_data = NULL;                                     \
		}                                                                   \
		lwc_string_unref(node_inst.name);                                   \
	} while (0)

static void assert_lwc_equals(lwc_string *string, const char *expected)
{
	assert(string != NULL);
	assert(expected != NULL);
	assert(strlen(expected) == lwc_string_length(string));
	assert(memcmp(lwc_string_data(string), expected, strlen(expected)) == 0);
}

static void assert_quad_value(const css_computed_border_image_value *value,
		uint8_t type, int32_t expected_int, css_unit unit)
{
	assert(value != NULL);
	assert(value->type == type);
	assert(FIXTOINT(value->value) == expected_int);
	assert(value->unit == unit);
}

static void test_background_boxes_plain(void)
{
	const char *css =
			"div {"
			" background-clip: content-box;"
			" background-origin: border-box;"
			" }";
	css_stylesheet *sheet = make_sheet(css);
	css_select_ctx *ctx = NULL;

	assert(css_select_ctx_create(&ctx) == CSS_OK);
	assert(css_select_ctx_append_sheet(ctx, sheet,
			CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

	SELECT_DIV(ctx);
	assert(style != NULL);
	assert(css_computed_background_clip(style) ==
			CSS_BACKGROUND_CLIP_CONTENT_BOX);
	assert(css_computed_background_origin(style) ==
			CSS_BACKGROUND_ORIGIN_BORDER_BOX);
	CLEANUP_DIV();

	css_select_ctx_destroy(ctx);
	css_stylesheet_destroy(sheet);
	printf("PASS: test_background_boxes_plain\n");
}

static void test_background_boxes_with_var(void)
{
	const char *css =
			"div {"
			" --clip-box: content-box;"
			" --origin-box: border-box;"
			" background-clip: var(--clip-box);"
			" background-origin: var(--origin-box);"
			" }";
	css_stylesheet *sheet = make_sheet(css);
	css_select_ctx *ctx = NULL;

	assert(css_select_ctx_create(&ctx) == CSS_OK);
	assert(css_select_ctx_append_sheet(ctx, sheet,
			CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

	SELECT_DIV(ctx);
	assert(style != NULL);
	assert(css_computed_background_clip(style) ==
			CSS_BACKGROUND_CLIP_CONTENT_BOX);
	assert(css_computed_background_origin(style) ==
			CSS_BACKGROUND_ORIGIN_BORDER_BOX);
	CLEANUP_DIV();

	css_select_ctx_destroy(ctx);
	css_stylesheet_destroy(sheet);
	printf("PASS: test_background_boxes_with_var\n");
}

static void test_border_image_shorthand_with_var(void)
{
	const char *css =
			"div {"
			" --border-all: url(border.png) 10 fill / 2 / 3 round space;"
			" border-image: var(--border-all);"
			" }";
	css_stylesheet *sheet = make_sheet(css);
	css_select_ctx *ctx = NULL;
	lwc_string *url = NULL;
	uint8_t h = 0;
	uint8_t v = 0;
	css_computed_border_image_slice_data slice;
	css_computed_border_image_width_data width;
	css_computed_border_image_outset_data outset;

	assert(css_select_ctx_create(&ctx) == CSS_OK);
	assert(css_select_ctx_append_sheet(ctx, sheet,
			CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

	SELECT_DIV(ctx);
	assert(style != NULL);

	assert(css_computed_border_image_source(style, &url) ==
			CSS_BORDER_IMAGE_SOURCE_IMAGE);
	assert_lwc_equals(url, "border.png");

	assert(css_computed_border_image_repeat(style, &h, &v) ==
			CSS_BORDER_IMAGE_REPEAT_SET);
	assert(h == CSS_BORDER_IMAGE_REPEAT_ROUND);
	assert(v == CSS_BORDER_IMAGE_REPEAT_SPACE);

	assert(css_computed_border_image_slice(style, &slice) ==
			CSS_BORDER_IMAGE_SLICE_SET);
	assert(slice.fill == true);
	for (uint32_t i = 0; i < 4; i++) {
		assert_quad_value(&slice.values[i], CSS_BORDER_IMAGE_SLICE_NUMBER,
				10, CSS_UNIT_PX);
	}

	assert(css_computed_border_image_width(style, &width) ==
			CSS_BORDER_IMAGE_WIDTH_SET);
	for (uint32_t i = 0; i < 4; i++) {
		assert_quad_value(&width.values[i], CSS_BORDER_IMAGE_WIDTH_NUMBER,
				2, CSS_UNIT_PX);
	}

	assert(css_computed_border_image_outset(style, &outset) ==
			CSS_BORDER_IMAGE_OUTSET_SET);
	for (uint32_t i = 0; i < 4; i++) {
		assert_quad_value(&outset.values[i], CSS_BORDER_IMAGE_OUTSET_NUMBER,
				3, CSS_UNIT_PX);
	}

	CLEANUP_DIV();
	css_select_ctx_destroy(ctx);
	css_stylesheet_destroy(sheet);
	printf("PASS: test_border_image_shorthand_with_var\n");
}

static void test_border_image_longhands_with_var(void)
{
	const char *css =
			"div {"
			" --src: url(longhand.png);"
			" --slice: 25% fill;"
			" --width: auto 2 3px 4%;"
			" --outset: 1 2px 3 4px;"
			" --repeat: repeat round;"
			" border-image-source: var(--src);"
			" border-image-slice: var(--slice);"
			" border-image-width: var(--width);"
			" border-image-outset: var(--outset);"
			" border-image-repeat: var(--repeat);"
			" }";
	css_stylesheet *sheet = make_sheet(css);
	css_select_ctx *ctx = NULL;
	lwc_string *url = NULL;
	uint8_t h = 0;
	uint8_t v = 0;
	css_computed_border_image_slice_data slice;
	css_computed_border_image_width_data width;
	css_computed_border_image_outset_data outset;

	assert(css_select_ctx_create(&ctx) == CSS_OK);
	assert(css_select_ctx_append_sheet(ctx, sheet,
			CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

	SELECT_DIV(ctx);
	assert(style != NULL);

	assert(css_computed_border_image_source(style, &url) ==
			CSS_BORDER_IMAGE_SOURCE_IMAGE);
	assert_lwc_equals(url, "longhand.png");

	assert(css_computed_border_image_slice(style, &slice) ==
			CSS_BORDER_IMAGE_SLICE_SET);
	assert(slice.fill == true);
	for (uint32_t i = 0; i < 4; i++) {
		assert_quad_value(&slice.values[i], CSS_BORDER_IMAGE_SLICE_PERCENT,
				25, CSS_UNIT_PCT);
	}

	assert(css_computed_border_image_width(style, &width) ==
			CSS_BORDER_IMAGE_WIDTH_SET);
	assert_quad_value(&width.values[0], CSS_BORDER_IMAGE_WIDTH_AUTO,
			0, CSS_UNIT_PX);
	assert_quad_value(&width.values[1], CSS_BORDER_IMAGE_WIDTH_NUMBER,
			2, CSS_UNIT_PX);
	assert_quad_value(&width.values[2], CSS_BORDER_IMAGE_WIDTH_LENGTH,
			3, CSS_UNIT_PX);
	assert_quad_value(&width.values[3], CSS_BORDER_IMAGE_WIDTH_PERCENT,
			4, CSS_UNIT_PCT);

	assert(css_computed_border_image_outset(style, &outset) ==
			CSS_BORDER_IMAGE_OUTSET_SET);
	assert_quad_value(&outset.values[0], CSS_BORDER_IMAGE_OUTSET_NUMBER,
			1, CSS_UNIT_PX);
	assert_quad_value(&outset.values[1], CSS_BORDER_IMAGE_OUTSET_LENGTH,
			2, CSS_UNIT_PX);
	assert_quad_value(&outset.values[2], CSS_BORDER_IMAGE_OUTSET_NUMBER,
			3, CSS_UNIT_PX);
	assert_quad_value(&outset.values[3], CSS_BORDER_IMAGE_OUTSET_LENGTH,
			4, CSS_UNIT_PX);

	assert(css_computed_border_image_repeat(style, &h, &v) ==
			CSS_BORDER_IMAGE_REPEAT_SET);
	assert(h == CSS_BORDER_IMAGE_REPEAT_REPEAT);
	assert(v == CSS_BORDER_IMAGE_REPEAT_ROUND);

	CLEANUP_DIV();
	css_select_ctx_destroy(ctx);
	css_stylesheet_destroy(sheet);
	printf("PASS: test_border_image_longhands_with_var\n");
}

int main(int argc, char **argv)
{
	UNUSED(argc);
	UNUSED(argv);

	printf("=== background/border-image unit tests ===\n");

	test_background_boxes_plain();
	test_background_boxes_with_var();
	test_border_image_shorthand_with_var();
	test_border_image_longhands_with_var();

	printf("=== All background/border-image tests PASSED ===\n");
	return 0;
}

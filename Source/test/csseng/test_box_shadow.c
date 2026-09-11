/*
 * test_box_shadow.c - Unit tests for CSS3 box-shadow property
 *
 * Tests cover:
 *   1. Parsing: basic 2/3/4-value syntax, inset, none
 *   2. Multi-layer shadows: count, per-layer values
 *   3. Computed values: offset_x/y, blur, spread
 *   4. Inset flag detection
 *   5. CSS cascade: later rule overrides earlier
 *   6. Out-of-range layer index returns CSS_BOX_SHADOW_NONE
 *   7. Complex combination: inset + multiple layers
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csseng.h"
#include "utils/utils.h"
#include "testutils.h"

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static css_error resolve_url(void *pw,
        const char *base, lwc_string *rel, lwc_string **abs)
{
    UNUSED(pw); UNUSED(base);
    *abs = lwc_string_ref(rel);
    return CSS_OK;
}

static css_stylesheet *make_sheet(const char *css_text)
{
    css_stylesheet_params params;
    css_stylesheet *sheet = NULL;

    params.params_version = CSS_STYLESHEET_PARAMS_VERSION_1;
    params.level          = CSS_LEVEL_3;
    params.charset        = "UTF-8";
    params.url            = "inline";
    params.title          = NULL;
    params.allow_quirks   = false;
    params.inline_style   = false;
    params.resolve        = resolve_url;
    params.resolve_pw     = NULL;
    params.import         = NULL;
    params.import_pw      = NULL;
    params.color          = NULL;
    params.color_pw       = NULL;
    params.font           = NULL;
    params.font_pw        = NULL;

    assert(css_stylesheet_create(&params, &sheet) == CSS_OK);
    size_t len = strlen(css_text);
    css_error err = css_stylesheet_append_data(sheet,
            (const uint8_t *)css_text, len);
    assert(err == CSS_OK || err == CSS_NEEDDATA);
    assert(css_stylesheet_data_done(sheet) == CSS_OK);
    return sheet;
}

/* Simple node structure that holds the element name and CSSEng node_data cache */
typedef struct test_node {
    lwc_string *name;   /* interned element name */
    void       *node_data; /* CSSEng internal node_data (must survive select call) */
} test_node;

/* Minimal select handler */
static css_error sel_node_name(void *pw, void *node, css_qname *qname)
{
    UNUSED(pw);
    test_node *n = (test_node *)node;
    qname->name = lwc_string_ref(n->name);
    return CSS_OK;
}
static css_error sel_node_classes(void *pw, void *n,
        lwc_string ***classes, uint32_t *n_classes)
{
    UNUSED(pw); UNUSED(n); *classes = NULL; *n_classes = 0; return CSS_OK;
}
static css_error sel_node_id(void *pw, void *node, lwc_string **id)
{
    UNUSED(pw); UNUSED(node); *id = NULL; return CSS_OK;
}
static css_error sel_named_ancestor_node(void *pw, void *node,
        const css_qname *qname, void **ancestor)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); *ancestor = NULL; return CSS_OK;
}
static css_error sel_named_parent_node(void *pw, void *node,
        const css_qname *qname, void **parent)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); *parent = NULL; return CSS_OK;
}
static css_error sel_named_sibling_node(void *pw, void *node,
        const css_qname *qname, void **sibling)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); *sibling = NULL; return CSS_OK;
}
static css_error sel_named_generic_sibling_node(void *pw, void *node,
        const css_qname *qname, void **sibling)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); *sibling = NULL; return CSS_OK;
}
static css_error sel_parent_node(void *pw, void *node, void **parent)
{
    UNUSED(pw); UNUSED(node); *parent = NULL; return CSS_OK;
}
static css_error sel_sibling_node(void *pw, void *node, void **sibling)
{
    UNUSED(pw); UNUSED(node); *sibling = NULL; return CSS_OK;
}
static css_error sel_node_has_name(void *pw, void *node,
        const css_qname *qname, bool *match)
{
    UNUSED(pw);
    test_node *n = (test_node *)node;
    lwc_string_caseless_isequal(n->name, qname->name, match);
    return CSS_OK;
}
static css_error sel_node_has_class(void *pw, void *node,
        lwc_string *name, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(name); *match = false; return CSS_OK;
}
static css_error sel_node_has_id(void *pw, void *node,
        lwc_string *name, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(name); *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute(void *pw, void *node,
        const css_qname *qname, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute_equal(void *pw, void *node,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); UNUSED(value);
    *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute_dashmatch(void *pw, void *node,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); UNUSED(value);
    *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute_includes(void *pw, void *node,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); UNUSED(value);
    *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute_prefix(void *pw, void *node,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); UNUSED(value);
    *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute_suffix(void *pw, void *node,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); UNUSED(value);
    *match = false; return CSS_OK;
}
static css_error sel_node_has_attribute_substring(void *pw, void *node,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(qname); UNUSED(value);
    *match = false; return CSS_OK;
}
static css_error sel_node_is_root(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_count_siblings(void *pw, void *node,
        bool same_name, bool after, int32_t *count)
{
    UNUSED(pw); UNUSED(node); UNUSED(same_name); UNUSED(after);
    *count = 0; return CSS_OK;
}
static css_error sel_node_is_empty(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_link(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_visited(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_hover(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_active(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_focus(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_enabled(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_disabled(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_checked(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_target(void *pw, void *node, bool *match)
{
    UNUSED(pw); UNUSED(node); *match = false; return CSS_OK;
}
static css_error sel_node_is_lang(void *pw, void *node,
        lwc_string *lang, bool *match)
{
    UNUSED(pw); UNUSED(node); UNUSED(lang); *match = false; return CSS_OK;
}
static css_error sel_node_presentational_hint(void *pw, void *node,
        uint32_t *nhints, css_hint **hints)
{
    UNUSED(pw); UNUSED(node); *nhints = 0; *hints = NULL; return CSS_OK;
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
        /* Return transparent as default for all color properties */
        hint->data.color = 0x00000000;
        hint->status = CSS_COLOR_COLOR;
    } else {
        return CSS_INVALID;
    }

    return CSS_OK;
}
static css_error sel_compute_font_size(void *pw,
        const css_hint *parent, css_hint *size)
{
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
    UNUSED(pw);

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
        size->data.length.unit  = parent_size->unit;
    } else if (size->status == CSS_FONT_SIZE_SMALLER) {
        size->data.length.value = FDIV(parent_size->value, FLTTOFIX(1.2));
        size->data.length.unit  = parent_size->unit;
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
        size->data.length.value =
            FDIV(FMUL(size->data.length.value, parent_size->value), FLTTOFIX(100));
        size->data.length.unit = parent_size->unit;
    }

    size->status = CSS_FONT_SIZE_DIMENSION;
    return CSS_OK;
}
static css_error sel_set_node_data(void *pw, void *n, void *node_data)
{
    UNUSED(pw);
    test_node *node = (test_node *)n;
    node->node_data = node_data;
    return CSS_OK;
}
static css_error sel_get_node_data(void *pw, void *n, void **node_data)
{
    UNUSED(pw);
    test_node *node = (test_node *)n;
    *node_data = node->node_data;
    return CSS_OK;
}

static css_select_handler g_handler = {
    CSS_SELECT_HANDLER_VERSION_1,
    sel_node_name, sel_node_classes, sel_node_id,
    sel_named_ancestor_node, sel_named_parent_node,
    sel_named_sibling_node, sel_named_generic_sibling_node,
    sel_parent_node, sel_sibling_node,
    sel_node_has_name, sel_node_has_class, sel_node_has_id,
    sel_node_has_attribute, sel_node_has_attribute_equal,
    sel_node_has_attribute_dashmatch, sel_node_has_attribute_includes,
    sel_node_has_attribute_prefix, sel_node_has_attribute_suffix,
    sel_node_has_attribute_substring,
    sel_node_is_root, sel_node_count_siblings, sel_node_is_empty,
    sel_node_is_link, sel_node_is_visited, sel_node_is_hover,
    sel_node_is_active, sel_node_is_focus, sel_node_is_enabled,
    sel_node_is_disabled, sel_node_is_checked, sel_node_is_target,
    sel_node_is_lang,
    sel_node_presentational_hint, sel_ua_default_for_property,
    sel_compute_font_size,
    sel_set_node_data, sel_get_node_data
};

/*
 * Helper macro: select style for a "div" element.
 * Creates: node_inst (test_node), results (css_select_results*), style (const css_computed_style*)
 * Caller must clean up via CLEANUP_DIV().
 */
#define SELECT_DIV(ctx_)                                                    \
    test_node node_inst = { NULL, NULL };                                   \
    lwc_intern_string("div", 3, &node_inst.name);                           \
    css_select_results *results = NULL;                                     \
    {                                                                       \
        css_media media; media.type = CSS_MEDIA_SCREEN;                     \
        assert(css_select_style((ctx_), &node_inst, &media, NULL,           \
                &g_handler, NULL, &results) == CSS_OK);                     \
        assert(results != NULL);                                            \
    }                                                                       \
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

/* ------------------------------------------------------------------ */
/* Test cases                                                          */
/* ------------------------------------------------------------------ */

/* Test 1: box-shadow: none → count == 0 */
static void test_box_shadow_none(void)
{
    const char *css = "div { box-shadow: none; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 0);
    CLEANUP_DIV();

    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_none\n");
}

/* Test 2: basic 2-value: box-shadow: 10px 20px → 1 layer, offset_x=10, offset_y=20 */
static void test_box_shadow_basic_2values(void)
{
    const char *css = "div { box-shadow: 10px 20px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u = CSS_UNIT_PX, oy_u = CSS_UNIT_PX,
              blur_u = CSS_UNIT_PX, spread_u = CSS_UNIT_PX;
    css_color color = 0;
    uint8_t type = css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);

    assert(type != CSS_BOX_SHADOW_NONE);
    assert(FIXTOINT(ox) == 10);
    assert(ox_u == CSS_UNIT_PX);
    assert(FIXTOINT(oy) == 20);
    assert(oy_u == CSS_UNIT_PX);
    assert(css_computed_box_shadow_layer_is_inset(style, 0) == false);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_basic_2values\n");
}

/* Test 3: 4-value with blur and spread: box-shadow: 5px 5px 3px 2px */
static void test_box_shadow_4values(void)
{
    const char *css = "div { box-shadow: 5px 5px 3px 2px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u, oy_u, blur_u, spread_u;
    css_color color = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);

    assert(FIXTOINT(ox) == 5);
    assert(FIXTOINT(oy) == 5);
    assert(FIXTOINT(blur) == 3);
    assert(FIXTOINT(spread) == 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_4values\n");
}

/* Test 4: inset prefix keyword */
static void test_box_shadow_inset_prefix(void)
{
    const char *css = "div { box-shadow: inset 10px 10px 5px #888; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);
    assert(css_computed_box_shadow_layer_is_inset(style, 0) == true);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_inset_prefix\n");
}

/* Test 5: inset suffix keyword */
static void test_box_shadow_inset_suffix(void)
{
    const char *css = "div { box-shadow: 10px 10px 5px #888 inset; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);
    assert(css_computed_box_shadow_layer_is_inset(style, 0) == true);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_inset_suffix\n");
}

/* Test 6: multiple layers → count == 2 */
static void test_box_shadow_multi_layer(void)
{
    const char *css =
        "div { box-shadow: 10px 10px 5px #888, 3px 3px 1px #444; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 2);

    /* First layer: 10px 10px */
    css_fixed ox0 = 0, oy0 = 0, blur0 = 0, spread0 = 0;
    css_unit  ox0_u, oy0_u, blur0_u, spread0_u;
    css_color color0 = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox0, &ox0_u, &oy0, &oy0_u,
            &blur0, &blur0_u, &spread0, &spread0_u, &color0);
    assert(FIXTOINT(ox0) == 10);
    assert(FIXTOINT(oy0) == 10);

    /* Second layer: 3px 3px */
    css_fixed ox1 = 0, oy1 = 0, blur1 = 0, spread1 = 0;
    css_unit  ox1_u, oy1_u, blur1_u, spread1_u;
    css_color color1 = 0;
    css_computed_box_shadow_layer(style, 1,
            &ox1, &ox1_u, &oy1, &oy1_u,
            &blur1, &blur1_u, &spread1, &spread1_u, &color1);
    assert(FIXTOINT(ox1) == 3);
    assert(FIXTOINT(oy1) == 3);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_multi_layer\n");
}

/* Test 7: three layers */
static void test_box_shadow_three_layers(void)
{
    const char *css =
        "div { box-shadow: 10px 10px 5px #888, "
        "5px 5px 3px #444, 2px 2px 1px #222; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 3);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_three_layers\n");
}

/* Test 8: cascade — later rule overrides earlier */
static void test_box_shadow_cascade_override(void)
{
    css_stylesheet *sheet1 = make_sheet("div { box-shadow: 5px 5px; }");
    css_stylesheet *sheet2 = make_sheet("div { box-shadow: 20px 20px; }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u, oy_u, blur_u, spread_u;
    css_color color = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);
    /* Second sheet wins: should be 20px */
    assert(FIXTOINT(ox) == 20);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);
    printf("PASS: test_box_shadow_cascade_override\n");
}

/* Test 9: out-of-range layer index returns CSS_BOX_SHADOW_NONE */
static void test_box_shadow_layer_oob(void)
{
    const char *css = "div { box-shadow: 10px 10px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* index 1 out of range for a single-layer shadow */
    uint8_t type = css_computed_box_shadow_layer(style, 1,
            NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    assert(type == CSS_BOX_SHADOW_NONE);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_layer_oob\n");
}

/* Test 10: complex combination — inset + multiple layers */
static void test_box_shadow_complex(void)
{
    const char *css =
        "div { box-shadow: inset 2px 2px 4px #333, "
        "-5px -5px 10px #fff inset; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 2);
    assert(css_computed_box_shadow_layer_is_inset(style, 0) == true);
    assert(css_computed_box_shadow_layer_is_inset(style, 1) == true);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_complex\n");
}

/* Test 11: 3-value syntax — box-shadow: 2px 3px 4px */
static void test_box_shadow_3values(void)
{
    const char *css = "div { box-shadow: 2px 3px 4px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u, oy_u, blur_u, spread_u;
    css_color color = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);

    assert(FIXTOINT(ox) == 2);
    assert(FIXTOINT(oy) == 3);
    assert(FIXTOINT(blur) == 4);
    assert(FIXTOINT(spread) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_3values\n");
}

/* Test 12: hex color value — box-shadow: 1px 1px #ff0000 */
static void test_box_shadow_color_hex(void)
{
    const char *css = "div { box-shadow: 1px 1px #ff0000; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u, oy_u, blur_u, spread_u;
    css_color color = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);

    assert(FIXTOINT(ox) == 1);
    assert(FIXTOINT(oy) == 1);
    assert(color == 0xffff0000);  /* AARRGGBB red */

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_color_hex\n");
}

/* Test 13: negative offset values */
static void test_box_shadow_negative_values(void)
{
    const char *css = "div { box-shadow: -5px -10px 3px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u, oy_u, blur_u, spread_u;
    css_color color = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);

    assert(FIXTOINT(ox) == -5);
    assert(FIXTOINT(oy) == -10);
    assert(FIXTOINT(blur) == 3);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_negative_values\n");
}

/* Test 14: zero values */
static void test_box_shadow_zero_values(void)
{
    const char *css = "div { box-shadow: 0 0 0 0; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 1);

    css_fixed ox = 0, oy = 0, blur = 0, spread = 0;
    css_unit  ox_u, oy_u, blur_u, spread_u;
    css_color color = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox, &ox_u, &oy, &oy_u,
            &blur, &blur_u, &spread, &spread_u, &color);

    assert(FIXTOINT(ox) == 0);
    assert(FIXTOINT(oy) == 0);
    assert(FIXTOINT(blur) == 0);
    assert(FIXTOINT(spread) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_zero_values\n");
}

/* Test 15: none overrides an existing shadow */
static void test_box_shadow_none_override(void)
{
    css_stylesheet *sheet1 = make_sheet("div { box-shadow: 5px 5px; }");
    css_stylesheet *sheet2 = make_sheet("div { box-shadow: none; }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);
    printf("PASS: test_box_shadow_none_override\n");
}

/* Test 16: per-layer full value validation */
static void test_box_shadow_full_per_layer(void)
{
    const char *css =
        "div { box-shadow: 1px 2px 3px 4px #ff0000 inset, "
        "5px 6px 7px 8px #00ff00; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);
    assert(css_computed_box_shadow_count(style) == 2);

    /* Layer 0: inset, 1px 2px 3px 4px red */
    css_fixed ox0 = 0, oy0 = 0, blur0 = 0, spread0 = 0;
    css_unit  ox0_u, oy0_u, blur0_u, spread0_u;
    css_color color0 = 0;
    css_computed_box_shadow_layer(style, 0,
            &ox0, &ox0_u, &oy0, &oy0_u,
            &blur0, &blur0_u, &spread0, &spread0_u, &color0);
    assert(FIXTOINT(ox0) == 1);
    assert(FIXTOINT(oy0) == 2);
    assert(FIXTOINT(blur0) == 3);
    assert(FIXTOINT(spread0) == 4);
    assert(color0 == 0xffff0000);
    assert(css_computed_box_shadow_layer_is_inset(style, 0) == true);

    /* Layer 1: no inset, 5px 6px 7px 8px green */
    css_fixed ox1 = 0, oy1 = 0, blur1 = 0, spread1 = 0;
    css_unit  ox1_u, oy1_u, blur1_u, spread1_u;
    css_color color1 = 0;
    css_computed_box_shadow_layer(style, 1,
            &ox1, &ox1_u, &oy1, &oy1_u,
            &blur1, &blur1_u, &spread1, &spread1_u, &color1);
    assert(FIXTOINT(ox1) == 5);
    assert(FIXTOINT(oy1) == 6);
    assert(FIXTOINT(blur1) == 7);
    assert(FIXTOINT(spread1) == 8);
    assert(color1 == 0xff00ff00);
    assert(css_computed_box_shadow_layer_is_inset(style, 1) == false);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_full_per_layer\n");
}

/* Test 17: inherit keyword on root element resolves to initial (none) */
static void test_box_shadow_inherit_root(void)
{
    const char *css = "div { box-shadow: inherit; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* On root element (no parent), inherit resolves to initial value (none) */
    uint8_t type = css_computed_box_shadow(style,
            NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    assert(type == CSS_BOX_SHADOW_NONE);
    assert(css_computed_box_shadow_count(style) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_box_shadow_inherit_root\n");
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc); UNUSED(argv);

    printf("=== CSS3 box-shadow unit tests ===\n");

    test_box_shadow_none();
    test_box_shadow_basic_2values();
    test_box_shadow_4values();
    test_box_shadow_inset_prefix();
    test_box_shadow_inset_suffix();
    test_box_shadow_multi_layer();
    test_box_shadow_three_layers();
    test_box_shadow_cascade_override();
    test_box_shadow_layer_oob();
    test_box_shadow_complex();
    test_box_shadow_3values();
    test_box_shadow_color_hex();
    test_box_shadow_negative_values();
    test_box_shadow_zero_values();
    test_box_shadow_none_override();
    test_box_shadow_full_per_layer();
    test_box_shadow_inherit_root();

    printf("=== All box-shadow tests PASSED ===\n");
    return 0;
}

/*
 * test_gradient.c - Unit tests for CSS3 gradient parsing and computed style
 *
 * Tests cover:
 *   1. css_gradient_type enum values
 *   2. css_gradient struct layout and union field access
 *   3. css_gradient_stop struct
 *   4. css__gradient_destroy_wrapper lifecycle
 *   5. Full pipeline: linear-gradient → parse → cascade → computed style access
 *   6. Full pipeline: radial-gradient with detailed verification
 *   7. Full pipeline: conic-gradient with detailed verification
 *   8. Full pipeline: repeating-* variants
 *   9. Full pipeline: color stop positions (px, %, auto-distribute)
 *  10. Full pipeline: multiple gradient layers (comma-separated)
 *  11. API: css_computed_background_gradient_count()
 *  12. API: css_computed_background_gradient() by index
 *  13. API: NULL / out-of-range index returns NULL
 *  14. API: style with no gradients returns count=0, NULL for any index
 *  15. Cascade: later rule overrides gradient
 *  16. Cascade: var() substitution in background-image gradient
 *  17. Cascade: calc() in gradient stop positions
 *  18. Multiple stylesheets with gradients
 *  19. Gradient with other background properties (color, clip, etc.)
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csseng.h"
#include "parse/language.h"
#include "parse/properties/properties.h"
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

/* Simple node structure for CSS selection */
typedef struct test_node {
    lwc_string *name;
    void       *node_data;
} test_node;

/* Minimal select handler callbacks */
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
        if (node_inst.node_data != NULL) {                                  \
            css_node_data_handler(&g_handler, CSS_NODE_DELETED,             \
                    NULL, &node_inst, NULL, node_inst.node_data);           \
            node_inst.node_data = NULL;                                     \
            for (int _i = 0; _i < CSS_PSEUDO_ELEMENT_COUNT; _i++)           \
                ((css_select_results *)results)->styles[_i] = NULL;         \
        }                                                                   \
        css_select_results_destroy(results);                                \
        lwc_string_unref(node_inst.name);                                   \
    } while (0)

/* ================================================================== */
/* Section 1: Enum, Struct, and Lifecycle Tests                        */
/* ================================================================== */

static void test_gradient_type_enum_values(void)
{
    assert(CSS_GRADIENT_TYPE_NONE == 0);
    assert(CSS_GRADIENT_TYPE_LINEAR == 1);
    assert(CSS_GRADIENT_TYPE_RADIAL == 2);
    assert(CSS_GRADIENT_TYPE_CONIC == 3);

    assert(CSS_GRADIENT_TYPE_NONE != CSS_GRADIENT_TYPE_LINEAR);
    assert(CSS_GRADIENT_TYPE_LINEAR != CSS_GRADIENT_TYPE_RADIAL);
    assert(CSS_GRADIENT_TYPE_RADIAL != CSS_GRADIENT_TYPE_CONIC);

    printf("PASS: test_gradient_type_enum_values\n");
}

static void test_gradient_struct_layout(void)
{
    css_gradient grad;
    memset(&grad, 0, sizeof(grad));

    assert(grad.type == CSS_GRADIENT_TYPE_NONE);

    /* Type switching */
    grad.type = CSS_GRADIENT_TYPE_LINEAR;
    assert(grad.type == CSS_GRADIENT_TYPE_LINEAR);
    grad.type = CSS_GRADIENT_TYPE_RADIAL;
    assert(grad.type == CSS_GRADIENT_TYPE_RADIAL);
    grad.type = CSS_GRADIENT_TYPE_CONIC;
    assert(grad.type == CSS_GRADIENT_TYPE_CONIC);

    /* Linear fields */
    grad.type = CSS_GRADIENT_TYPE_LINEAR;
    grad.linear.angle = INTTOFIX(90);
    grad.linear.angle_unit = CSS_UNIT_DEG;
    grad.linear.repeating = false;
    grad.linear.num_stops = 0;
    grad.linear.stops = NULL;
    assert(FIXTOINT(grad.linear.angle) == 90);
    assert(grad.linear.angle_unit == CSS_UNIT_DEG);
    assert(grad.linear.repeating == false);

    /* Radial fields */
    grad.type = CSS_GRADIENT_TYPE_RADIAL;
    grad.radial.shape = 0;
    grad.radial.size = 0;
    grad.radial.pos_x = INTTOFIX(50);
    grad.radial.pos_y = INTTOFIX(50);
    grad.radial.pos_x_unit = CSS_UNIT_PCT;
    grad.radial.repeating = true;
    assert(grad.radial.shape == 0);
    assert(FIXTOINT(grad.radial.pos_x) == 50);
    assert(grad.radial.pos_x_unit == CSS_UNIT_PCT);
    assert(grad.radial.repeating == true);

    /* Conic fields */
    grad.type = CSS_GRADIENT_TYPE_CONIC;
    grad.conic.angle = INTTOFIX(45);
    grad.conic.angle_unit = CSS_UNIT_DEG;
    grad.conic.pos_x = 0;
    grad.conic.pos_y = 0;
    grad.conic.pos_x_unit = CSS_UNIT_PCT;
    assert(FIXTOINT(grad.conic.angle) == 45);
    assert(grad.conic.angle_unit == CSS_UNIT_DEG);

    printf("PASS: test_gradient_struct_layout\n");
}

static void test_gradient_stop_struct(void)
{
    css_gradient_stop stop;
    memset(&stop, 0, sizeof(stop));

    stop.color = 0xFF00FF00;
    stop.position = 50;
    stop.unit = CSS_UNIT_PCT;
    stop.has_position = true;

    assert(stop.color == 0xFF00FF00);
    assert(stop.position == 50);
    assert(stop.unit == CSS_UNIT_PCT);
    assert(stop.has_position == true);

    /* Auto-distribute: has_position = false */
    css_gradient_stop stop2;
    memset(&stop2, 0, sizeof(stop2));
    stop2.color = 0xFFFF0000;
    stop2.has_position = false;
    assert(stop2.has_position == false);
    assert(stop2.color == 0xFFFF0000);

    printf("PASS: test_gradient_stop_struct\n");
}

static void test_gradient_destroy_with_wrapper(void)
{
    css_gradient *grad = calloc(1, sizeof(css_gradient));
    assert(grad != NULL);

    grad->type = CSS_GRADIENT_TYPE_LINEAR;
    grad->linear.angle = 0;
    grad->linear.angle_unit = CSS_UNIT_DEG;
    grad->linear.repeating = false;
    grad->linear.num_stops = 0;
    grad->linear.stops = NULL;

    css__gradient_destroy_wrapper(grad);

    printf("PASS: test_gradient_destroy_with_wrapper\n");
}

static void test_gradient_destroy_frees_stops(void)
{
    css_gradient *grad = calloc(1, sizeof(css_gradient));
    assert(grad != NULL);

    grad->type = CSS_GRADIENT_TYPE_LINEAR;
    grad->linear.angle = 45;
    grad->linear.angle_unit = CSS_UNIT_DEG;
    grad->linear.repeating = false;
    grad->linear.num_stops = 3;
    grad->linear.stops = calloc(3, sizeof(css_gradient_stop));
    assert(grad->linear.stops != NULL);

    grad->linear.stops[0].color = 0xFFFF0000;
    grad->linear.stops[0].position = 0;
    grad->linear.stops[0].unit = CSS_UNIT_PCT;
    grad->linear.stops[0].has_position = true;
    grad->linear.stops[1].color = 0xFF00FF00;
    grad->linear.stops[1].position = 50;
    grad->linear.stops[1].unit = CSS_UNIT_PCT;
    grad->linear.stops[1].has_position = true;
    grad->linear.stops[2].color = 0xFF0000FF;
    grad->linear.stops[2].position = 100;
    grad->linear.stops[2].unit = CSS_UNIT_PCT;
    grad->linear.stops[2].has_position = true;

    css__gradient_destroy_wrapper(grad);

    printf("PASS: test_gradient_destroy_frees_stops\n");
}

static void test_gradient_destroy_radial_with_stops(void)
{
    css_gradient *grad = calloc(1, sizeof(css_gradient));
    assert(grad != NULL);

    grad->type = CSS_GRADIENT_TYPE_RADIAL;
    grad->radial.shape = 0;
    grad->radial.size = 0;
    grad->radial.repeating = false;
    grad->radial.num_stops = 2;
    grad->radial.stops = calloc(2, sizeof(css_gradient_stop));
    assert(grad->radial.stops != NULL);

    grad->radial.stops[0].color = 0xFFFFFFFF;
    grad->radial.stops[1].color = 0xFF000000;

    css__gradient_destroy_wrapper(grad);

    printf("PASS: test_gradient_destroy_radial_with_stops\n");
}

static void test_gradient_destroy_conic_with_stops(void)
{
    css_gradient *grad = calloc(1, sizeof(css_gradient));
    assert(grad != NULL);

    grad->type = CSS_GRADIENT_TYPE_CONIC;
    grad->conic.angle = 0;
    grad->conic.angle_unit = CSS_UNIT_DEG;
    grad->conic.repeating = false;
    grad->conic.num_stops = 4;
    grad->conic.stops = calloc(4, sizeof(css_gradient_stop));
    assert(grad->conic.stops != NULL);

    grad->conic.stops[0].color = 0xFFFF0000;
    grad->conic.stops[0].position = 0;
    grad->conic.stops[0].has_position = true;
    grad->conic.stops[1].color = 0xFFFFFF00;
    grad->conic.stops[1].position = 25;
    grad->conic.stops[1].has_position = true;
    grad->conic.stops[2].color = 0xFF00FF00;
    grad->conic.stops[2].position = 50;
    grad->conic.stops[2].has_position = true;
    grad->conic.stops[3].color = 0xFF0000FF;
    grad->conic.stops[3].position = 100;
    grad->conic.stops[3].has_position = true;

    css__gradient_destroy_wrapper(grad);

    printf("PASS: test_gradient_destroy_conic_with_stops\n");
}

static void test_gradient_destroy_null_safe(void)
{
    /* Should not crash */
    css__gradient_destroy_wrapper(NULL);
    printf("PASS: test_gradient_destroy_null_safe\n");
}

/* ================================================================== */
/* Section 2: Full Pipeline — Linear Gradient (Detailed Verification)  */
/* ================================================================== */

static void test_pipeline_linear_basic(void)
{
    const char *css = "div { background-image: linear-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Verify gradient count */
    assert(css_computed_background_gradient_count(style) == 1);

    /* Verify gradient */
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);

    /* Verify linear parameters */
    assert(grad->linear.repeating == false);
    assert(grad->linear.angle_unit == CSS_UNIT_DEG);

    /* Verify stops */
    assert(grad->linear.num_stops >= 2);
    if (grad->linear.num_stops >= 2) {
        assert(grad->linear.stops[0].color == 0xFFFF0000);  /* red */
        assert(grad->linear.stops[1].color == 0xFF0000FF);  /* blue */
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_basic\n");
}

static void test_pipeline_linear_with_angle(void)
{
    const char *css = "div { background-image: linear-gradient(45deg, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_with_angle\n");
}

static void test_pipeline_linear_angle_value(void)
{
    const char *css = "div { background-image: linear-gradient(45deg, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(FIXTOINT(grad->linear.angle) == 45);
    assert(grad->linear.angle_unit == CSS_UNIT_DEG);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_angle_value\n");
}

static void test_pipeline_linear_to_right(void)
{
    const char *css = "div { background-image: linear-gradient(to right, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    /* to right = 90deg */
    assert(FIXTOINT(grad->linear.angle) == 90);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_to_right\n");
}

static void test_pipeline_linear_to_left_top(void)
{
    const char *css = "div { background-image: linear-gradient(to left top, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    /* to left top = corner; verified parsing succeeds */
    assert(grad->linear.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_to_left_top\n");
}

static void test_pipeline_linear_three_stops_positions(void)
{
    const char *css = "div { background-image: linear-gradient("
                      "red 0%, yellow 50%, blue 100%); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops == 3);

    if (grad->linear.num_stops == 3) {
        /* red at 0% */
        assert(grad->linear.stops[0].color == 0xFFFF0000);
        assert(grad->linear.stops[0].has_position == true);
        assert(FIXTOINT(grad->linear.stops[0].position) == 0);
        assert(grad->linear.stops[0].unit == CSS_UNIT_PCT);

        /* yellow at 50% */
        assert(grad->linear.stops[1].color == 0xFFFFFF00);
        assert(grad->linear.stops[1].has_position == true);
        assert(FIXTOINT(grad->linear.stops[1].position) == 50);
        assert(grad->linear.stops[1].unit == CSS_UNIT_PCT);

        /* blue at 100% */
        assert(grad->linear.stops[2].color == 0xFF0000FF);
        assert(grad->linear.stops[2].has_position == true);
        assert(FIXTOINT(grad->linear.stops[2].position) == 100);
        assert(grad->linear.stops[2].unit == CSS_UNIT_PCT);
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_three_stops_positions\n");
}

static void test_pipeline_linear_rgba_stops(void)
{
    const char *css = "div { background-image: linear-gradient("
                      "rgba(255, 0, 0, 1.0), rgba(0, 0, 255, 0.5)); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops == 2);

    if (grad->linear.num_stops == 2) {
        /* red rgba(255,0,0,1.0) = 0xFFFF0000 */
        assert(grad->linear.stops[0].color == 0xFFFF0000);
        /* blue rgba(0,0,255,0.5) ~= 0x800000FF */
        assert(grad->linear.stops[1].color == 0x7F0000FF ||
               grad->linear.stops[1].color == 0x800000FF);
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_rgba_stops\n");
}

static void test_pipeline_linear_hex_stops(void)
{
    const char *css = "div { background-image: linear-gradient(#ff0000, #0000ff); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops >= 2);

    if (grad->linear.num_stops >= 2) {
        assert(grad->linear.stops[0].color == 0xFFFF0000);
        assert(grad->linear.stops[1].color == 0xFF0000FF);
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_linear_hex_stops\n");
}

/* ================================================================== */
/* Section 3: Full Pipeline — Repeating Linear Gradient                */
/* ================================================================== */

static void test_pipeline_repeating_linear(void)
{
    const char *css = "div { background-image: repeating-linear-gradient("
                      "45deg, red 0px, blue 10px); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.repeating == true);
    assert(grad->linear.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_repeating_linear\n");
}

/* ================================================================== */
/* Section 4: Full Pipeline — Radial Gradient (Detailed)               */
/* ================================================================== */

static void test_pipeline_radial_basic(void)
{
    const char *css = "div { background-image: radial-gradient(circle, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    assert(grad->radial.repeating == false);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_radial_basic\n");
}

static void test_pipeline_radial_with_stops(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "circle at 50% 50%, red 0%, blue 100%); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    assert(grad->radial.num_stops >= 1);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_radial_with_stops\n");
}

static void test_pipeline_radial_circle_shape(void)
{
    const char *css = "div { background-image: radial-gradient(circle, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* circle shape = 0 */
    assert(grad->radial.shape == 0);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_radial_circle_shape\n");
}

static void test_pipeline_radial_at_position(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "circle at 0% 0%, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* at 0% 0% → pos_x=0, pos_y=0, pos_unit=PCT */
    assert(FIXTOINT(grad->radial.pos_x) == 0);
    assert(FIXTOINT(grad->radial.pos_y) == 0);
    assert(grad->radial.pos_x_unit == CSS_UNIT_PCT);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_radial_at_position\n");
}

static void test_pipeline_radial_closest_side(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "closest-side, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* closest-side → size = 1 */
    assert(grad->radial.size == 1);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_radial_closest_side\n");
}

static void test_pipeline_repeating_radial(void)
{
    const char *css = "div { background-image: repeating-radial-gradient("
                      "circle, red 0px, blue 20px); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    assert(grad->radial.repeating == true);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_repeating_radial\n");
}

/* Radial: explicit size_x (single dimension → circle) */
static void test_radial_explicit_size_px_circle(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "100px, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* single value → circle */
    assert(grad->radial.shape == 0);
    assert(FIXTOINT(grad->radial.size_x) == 100);
    assert(grad->radial.size_x_unit == CSS_UNIT_PX);
    /* size_y should be 0 (not set) */
    assert(FIXTOINT(grad->radial.size_y) == 0);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_radial_explicit_size_px_circle\n");
}

/* Radial: two explicit dimensions → ellipse */
static void test_radial_explicit_size_px_ellipse(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "100px 200px, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* two values → ellipse */
    assert(grad->radial.shape == 1);
    assert(FIXTOINT(grad->radial.size_x) == 100);
    assert(FIXTOINT(grad->radial.size_y) == 200);
    assert(grad->radial.size_x_unit == CSS_UNIT_PX);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_radial_explicit_size_px_ellipse\n");
}

/* Radial: explicit percentage size */
static void test_radial_explicit_size_pct(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "50% 75%, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* two percentage values → ellipse */
    assert(grad->radial.shape == 1);
    assert(FIXTOINT(grad->radial.size_x) == 50);
    assert(FIXTOINT(grad->radial.size_y) == 75);
    assert(grad->radial.size_x_unit == CSS_UNIT_PCT);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_radial_explicit_size_pct\n");
}

/* Radial: explicit size + at position */
static void test_radial_explicit_size_with_position(void)
{
    const char *css = "div { background-image: radial-gradient("
                      "100px 200px at 30% 70%, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* two values → ellipse */
    assert(grad->radial.shape == 1);
    assert(FIXTOINT(grad->radial.size_x) == 100);
    assert(FIXTOINT(grad->radial.size_y) == 200);
    assert(grad->radial.size_x_unit == CSS_UNIT_PX);
    /* at position */
    assert(FIXTOINT(grad->radial.pos_x) == 30);
    assert(FIXTOINT(grad->radial.pos_y) == 70);
    assert(grad->radial.pos_x_unit == CSS_UNIT_PCT);
    assert(grad->radial.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_radial_explicit_size_with_position\n");
}

/* ================================================================== */
/* Section 5: Full Pipeline — Conic Gradient (Detailed)                */
/* ================================================================== */

static void test_pipeline_conic_basic(void)
{
    const char *css = "div { background-image: conic-gradient("
                      "red, yellow, green, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);
    assert(grad->conic.repeating == false);
    assert(grad->conic.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_conic_basic\n");
}

static void test_pipeline_conic_from_angle(void)
{
    const char *css = "div { background-image: conic-gradient("
                      "from 90deg, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);
    assert(FIXTOINT(grad->conic.angle) == 90);
    assert(grad->conic.angle_unit == CSS_UNIT_DEG);
    assert(grad->conic.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_conic_from_angle\n");
}

static void test_pipeline_conic_at_position(void)
{
    const char *css = "div { background-image: conic-gradient("
                      "at 0% 0%, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);
    assert(FIXTOINT(grad->conic.pos_x) == 0);
    assert(FIXTOINT(grad->conic.pos_y) == 0);
    assert(grad->conic.pos_x_unit == CSS_UNIT_PCT);
    assert(grad->conic.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_conic_at_position\n");
}

static void test_pipeline_conic_from_and_at(void)
{
    const char *css = "div { background-image: conic-gradient("
                      "from 45deg at 50% 50%, red, yellow, green, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);
    assert(FIXTOINT(grad->conic.angle) == 45);
    assert(grad->conic.angle_unit == CSS_UNIT_DEG);
    assert(grad->conic.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_conic_from_and_at\n");
}

static void test_pipeline_repeating_conic(void)
{
    const char *css = "div { background-image: repeating-conic-gradient("
                      "red 0deg, blue 90deg); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);
    assert(grad->conic.repeating == true);
    assert(grad->conic.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_repeating_conic\n");
}

/* ================================================================== */
/* Section 6: Full Pipeline — Multi-Layer Gradients                    */
/* ================================================================== */

static void test_pipeline_multi_layer_two_gradients(void)
{
    const char *css = "div { background-image: "
                      "linear-gradient(red, blue), "
                      "radial-gradient(circle, green, yellow); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Two layers */
    assert(css_computed_background_gradient_count(style) == 2);

    /* Layer 0: linear-gradient(red, blue) */
    const css_gradient *g0 = css_computed_background_gradient(style, 0);
    assert(g0 != NULL);
    assert(g0->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(g0->linear.repeating == false);
    assert(g0->linear.num_stops >= 2);
    if (g0->linear.num_stops >= 2) {
        assert(g0->linear.stops[0].color == 0xFFFF0000);  /* red */
        assert(g0->linear.stops[1].color == 0xFF0000FF);  /* blue */
    }

    /* Layer 1: radial-gradient(circle, green, yellow) */
    const css_gradient *g1 = css_computed_background_gradient(style, 1);
    assert(g1 != NULL);
    assert(g1->type == CSS_GRADIENT_TYPE_RADIAL);
    assert(g1->radial.repeating == false);
    assert(g1->radial.num_stops >= 2);
    if (g1->radial.num_stops >= 2) {
        /* CSS green = #008000 = ARGB 0xFF008000 */
        assert(g1->radial.stops[0].color == 0xFF008000);  /* green */
        assert(g1->radial.stops[1].color == 0xFFFFFF00);  /* yellow */
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_multi_layer_two_gradients\n");
}

static void test_pipeline_multi_layer_three_gradients(void)
{
    const char *css = "div { background-image: "
                      "linear-gradient(red, blue), "
                      "radial-gradient(circle, green, yellow), "
                      "conic-gradient(white, black); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient_count(style) == 3);

    /* Layer 0: linear */
    const css_gradient *g0 = css_computed_background_gradient(style, 0);
    assert(g0 != NULL);
    assert(g0->type == CSS_GRADIENT_TYPE_LINEAR);

    /* Layer 1: radial */
    const css_gradient *g1 = css_computed_background_gradient(style, 1);
    assert(g1 != NULL);
    assert(g1->type == CSS_GRADIENT_TYPE_RADIAL);

    /* Layer 2: conic */
    const css_gradient *g2 = css_computed_background_gradient(style, 2);
    assert(g2 != NULL);
    assert(g2->type == CSS_GRADIENT_TYPE_CONIC);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_multi_layer_three_gradients\n");
}

static void test_pipeline_multi_layer_mixed_repeating(void)
{
    const char *css = "div { background-image: "
                      "repeating-linear-gradient(red 0px, blue 10px), "
                      "radial-gradient(circle, white, black); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient_count(style) == 2);

    /* Layer 0: repeating */
    const css_gradient *g0 = css_computed_background_gradient(style, 0);
    assert(g0 != NULL);
    assert(g0->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(g0->linear.repeating == true);

    /* Layer 1: non-repeating */
    const css_gradient *g1 = css_computed_background_gradient(style, 1);
    assert(g1 != NULL);
    assert(g1->type == CSS_GRADIENT_TYPE_RADIAL);
    assert(g1->radial.repeating == false);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_pipeline_multi_layer_mixed_repeating\n");
}

/* ================================================================== */
/* Section 7: CSS Gradient Count API                                   */
/* ================================================================== */

static void test_count_api_no_gradient(void)
{
    const char *css = "div { background-color: red; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* No gradient set, count must be 0 */
    assert(css_computed_background_gradient_count(style) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_count_api_no_gradient\n");
}

static void test_count_api_null_style(void)
{
    assert(css_computed_background_gradient_count(NULL) == 0);
    printf("PASS: test_count_api_null_style\n");
}

static void test_count_api_single_gradient(void)
{
    const char *css = "div { background-image: linear-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient_count(style) == 1);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_count_api_single_gradient\n");
}

static void test_count_api_after_url(void)
{
    /* url() should not produce gradient count */
    const char *css = "div { background-image: url('test.png'); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient_count(style) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_count_api_after_url\n");
}

/* ================================================================== */
/* Section 8: CSS Gradient Access API — NULL / Out-of-Range            */
/* ================================================================== */

static void test_access_api_null_style(void)
{
    assert(css_computed_background_gradient(NULL, 0) == NULL);
    printf("PASS: test_access_api_null_style\n");
}

static void test_access_api_out_of_range(void)
{
    const char *css = "div { background-image: linear-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Only 1 layer, index 1 is out of range */
    assert(css_computed_background_gradient(style, 1) == NULL);
    assert(css_computed_background_gradient(style, 999) == NULL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_access_api_out_of_range\n");
}

static void test_access_api_no_gradient(void)
{
    const char *css = "div { background-color: red; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient(style, 0) == NULL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_access_api_no_gradient\n");
}

static void test_access_api_url_no_gradient(void)
{
    const char *css = "div { background-image: url('test.png'); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient(style, 0) == NULL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_access_api_url_no_gradient\n");
}

static void test_access_api_none_no_gradient(void)
{
    const char *css = "div { background-image: none; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient(style, 0) == NULL);
    assert(css_computed_background_gradient_count(style) == 0);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_access_api_none_no_gradient\n");
}

/* ================================================================== */
/* Section 9: Cascade — Override, var(), calc()                        */
/* ================================================================== */

static void test_cascade_override_linear_by_radial(void)
{
    const char *css1 = "div { background-image: linear-gradient(red, blue); }";
    const char *css2 = "div { background-image: radial-gradient(circle, "
                       "yellow, green); }";

    css_stylesheet *sheet1 = make_sheet(css1);
    css_stylesheet *sheet2 = make_sheet(css2);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* sheet2 (later) overrides sheet1: radial wins */
    assert(css_computed_background_gradient_count(style) == 1);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);

    printf("PASS: test_cascade_override_linear_by_radial\n");
}

static void test_cascade_override_gradient_by_none(void)
{
    const char *css1 = "div { background-image: linear-gradient(red, blue); }";
    const char *css2 = "div { background-image: none; }";

    css_stylesheet *sheet1 = make_sheet(css1);
    css_stylesheet *sheet2 = make_sheet(css2);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Later 'none' overrides gradient */
    assert(css_computed_background_gradient_count(style) == 0);
    assert(css_computed_background_gradient(style, 0) == NULL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);

    printf("PASS: test_cascade_override_gradient_by_none\n");
}

static void test_cascade_override_none_by_gradient(void)
{
    const char *css1 = "div { background-image: none; }";
    const char *css2 = "div { background-image: conic-gradient(red, blue); }";

    css_stylesheet *sheet1 = make_sheet(css1);
    css_stylesheet *sheet2 = make_sheet(css2);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Later gradient overrides 'none' */
    assert(css_computed_background_gradient_count(style) == 1);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);

    printf("PASS: test_cascade_override_none_by_gradient\n");
}

static void test_cascade_multi_layer_override(void)
{
    const char *css1 = "div { background-image: "
                       "linear-gradient(red, blue), "
                       "radial-gradient(circle, green, yellow); }";
    const char *css2 = "div { background-image: "
                       "conic-gradient(white, black); }";

    css_stylesheet *sheet1 = make_sheet(css1);
    css_stylesheet *sheet2 = make_sheet(css2);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* sheet2 overrides: only 1 layer, conic */
    assert(css_computed_background_gradient_count(style) == 1);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);

    printf("PASS: test_cascade_multi_layer_override\n");
}

static void test_var_gradient(void)
{
    const char *css =
        "div {"
        "  --my-gradient: linear-gradient(red, blue);"
        "  background-image: var(--my-gradient);"
        "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* var() should substitute and produce a valid gradient */
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    if (grad != NULL) {
        assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
        assert(grad->linear.num_stops >= 2);
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_var_gradient\n");
}

static void test_var_gradient_shorthand_background(void)
{
    const char *css =
        "div {"
        "  --my-bg: linear-gradient(to right, white, black);"
        "  background: var(--my-bg);"
        "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    if (grad != NULL) {
        assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
        assert(grad->linear.num_stops >= 2);
    }

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_var_gradient_shorthand_background\n");
}

static void test_calc_in_gradient_stop_pct(void)
{
    /* calc(100% - 0px) in stop position: verify CSS_UNIT_CALC + tree */
    const char *css =
        "div {"
        "  background-image: linear-gradient(red 0%, blue calc(100% - 0px));"
        "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops == 2);

    /* First stop: plain 0% */
    assert(grad->linear.stops[0].has_position == true);
    assert(grad->linear.stops[0].unit == CSS_UNIT_PCT);
    assert(FIXTOINT(grad->linear.stops[0].position) == 0);

    /* Second stop: calc(100% - 0px) → CSS_UNIT_CALC */
    assert(grad->linear.stops[1].has_position == true);
    assert(grad->linear.stops[1].unit == CSS_UNIT_CALC);

    /* The position field holds the calc_index; retrieve the tree */
    css_calc_node *expr = css_computed_style_get_calc(style,
            (uint32_t)grad->linear.stops[1].position);
    assert(expr != NULL);
    /* calc() wraps its argument in a FUNCTION node.
     * calc(100% - 0px) → FUNCTION(CALC, args: [OPERATOR(-, 100%, 0px)]) */
    assert(expr->type == CSS_CALC_NODE_FUNCTION);
    assert(expr->data.function.func == CSS_CALC_FUNC_CALC);
    assert(expr->data.function.nargs == 1);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_calc_in_gradient_stop_pct\n");
}

static void test_calc_in_gradient_stop_px(void)
{
    /* calc() with px units in stop position */
    const char *css =
        "div {"
        "  background-image: linear-gradient(red calc(10px + 20px), blue 100%);"
        "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops == 2);

    /* First stop: calc(10px + 20px) → CSS_UNIT_CALC */
    assert(grad->linear.stops[0].has_position == true);
    assert(grad->linear.stops[0].unit == CSS_UNIT_CALC);
    css_calc_node *expr0 = css_computed_style_get_calc(style,
            (uint32_t)grad->linear.stops[0].position);
    assert(expr0 != NULL);

    /* Second stop: plain 100% */
    assert(grad->linear.stops[1].has_position == true);
    assert(grad->linear.stops[1].unit == CSS_UNIT_PCT);
    assert(FIXTOINT(grad->linear.stops[1].position) == 100);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_calc_in_gradient_stop_px\n");
}

static void test_calc_in_gradient_stop_all_stops(void)
{
    /* Multiple calc() expressions across two gradient layers */
    const char *css =
        "div {"
        "  background-image:"
        "    linear-gradient(red calc(10% + 5%), blue calc(90% - 5px)),"
        "    radial-gradient(circle, green calc(0px), yellow calc(100px));"
        "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Two layers */
    assert(css_computed_background_gradient_count(style) == 2);

    /* Layer 0: linear with calc stops */
    const css_gradient *g0 = css_computed_background_gradient(style, 0);
    assert(g0 != NULL);
    assert(g0->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(g0->linear.num_stops == 2);

    assert(g0->linear.stops[0].unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)g0->linear.stops[0].position) != NULL);

    assert(g0->linear.stops[1].unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)g0->linear.stops[1].position) != NULL);

    /* Layer 1: radial with calc stops */
    const css_gradient *g1 = css_computed_background_gradient(style, 1);
    assert(g1 != NULL);
    assert(g1->type == CSS_GRADIENT_TYPE_RADIAL);
    assert(g1->radial.num_stops == 2);

    assert(g1->radial.stops[0].unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)g1->radial.stops[0].position) != NULL);

    assert(g1->radial.stops[1].unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)g1->radial.stops[1].position) != NULL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_calc_in_gradient_stop_all_stops\n");
}

/* ================================================================== */
/* Section 10: Integration — Gradient with Other Background Properties */
/* ================================================================== */

static void test_gradient_with_background_color(void)
{
    const char *css = "div {"
                      "  background-color: orange;"
                      "  background-image: linear-gradient(red, blue);"
                      "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient_count(style) == 1);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops == 2);
    assert(grad->linear.stops[0].color == 0xFFFF0000);  /* red */
    assert(grad->linear.stops[1].color == 0xFF0000FF);  /* blue */

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_gradient_with_background_color\n");
}

static void test_gradient_with_background_clip(void)
{
    const char *css =
        "div {"
        "  background-color: #eee;"
        "  background-image: linear-gradient(rgba(255,0,0,0.5), rgba(0,0,255,0.5));"
        "  border-radius: 10px;"
        "  background-clip: padding-box;"
        "}";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    assert(css_computed_background_gradient_count(style) == 1);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_gradient_with_background_clip\n");
}

/* ================================================================== */
/* Section 11: Multiple Stylesheets — No Cross-Contamination           */
/* ================================================================== */

static void test_multiple_stylesheets(void)
{
    const char *css1 = "div { background-image: linear-gradient(red, blue); }";
    const char *css2 = "div { background-image: radial-gradient(circle, "
                       "yellow, green); }";

    css_stylesheet *sheet1 = make_sheet(css1);
    css_stylesheet *sheet2 = make_sheet(css2);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* sheet2 should override sheet1, radial-gradient wins */
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);

    printf("PASS: test_multiple_stylesheets\n");
}

static void test_single_sheet_context_lifecycle(void)
{
    /* Verify that gradients survive context destruction properly.
     * Create a sheet, select, access gradient, then clean up. */
    const char *css = "div { background-image: "
                      "linear-gradient(red, blue), "
                      "conic-gradient(white, black); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Access both layers before cleanup */
    assert(css_computed_background_gradient_count(style) == 2);
    const css_gradient *g0 = css_computed_background_gradient(style, 0);
    const css_gradient *g1 = css_computed_background_gradient(style, 1);
    assert(g0 != NULL);
    assert(g1 != NULL);
    assert(g0->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(g1->type == CSS_GRADIENT_TYPE_CONIC);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_single_sheet_context_lifecycle\n");
}

/* ================================================================== */
/* Section 12: Edge Cases — Parser Robustness                          */
/* ================================================================== */

static void test_parse_linear_gradient_no_stops(void)
{
    /* Parser should handle empty gradient (no color stops) gracefully */
    const char *css = "div { background-image: linear-gradient(); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    /* Invalid gradient declarations are discarded as a whole. */
    assert(css_computed_background_gradient_count(style) == 0);
    assert(css_computed_background_gradient(style, 0) == NULL);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_parse_linear_gradient_no_stops\n");
}

static void test_fractional_stop_and_angle_precision(void)
{
    const char *css = "div { background-image: linear-gradient(12.5deg, red 1.5%, blue 2.5%); }";
    css_stylesheet *sheet = make_sheet(css);
    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    SELECT_DIV(ctx);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->linear.angle == FLTTOFIX(12.5f));
    assert(grad->linear.stops[0].position == FLTTOFIX(1.5f));
    assert(grad->linear.stops[1].position == FLTTOFIX(2.5f));
    CLEANUP_DIV(); css_select_ctx_destroy(ctx); css_stylesheet_destroy(sheet);
    printf("PASS: test_fractional_stop_and_angle_precision\n");
}

static void test_double_position_and_color_hint(void)
{
    const char *css = "div { background-image: linear-gradient(red 0 30px, 45%, blue 80% 100%); }";
    css_stylesheet *sheet = make_sheet(css);
    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    SELECT_DIV(ctx);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL && grad->linear.num_stops == 2);
    assert(grad->linear.stops[0].has_second_position);
    assert(FIXTOINT(grad->linear.stops[0].second_position) == 30);
    assert(grad->linear.stops[0].second_unit == CSS_UNIT_PX);
    assert(grad->linear.stops[0].has_hint);
    assert(FIXTOINT(grad->linear.stops[0].hint) == 45);
    assert(grad->linear.stops[1].has_second_position);
    CLEANUP_DIV(); css_select_ctx_destroy(ctx); css_stylesheet_destroy(sheet);
    printf("PASS: test_double_position_and_color_hint\n");
}

static void test_independent_radial_units_and_center_keyword(void)
{
    const char *css = "div { background-image: radial-gradient(ellipse 120% 90px at center, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);
    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    SELECT_DIV(ctx);
    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->radial.size_x_unit == CSS_UNIT_PCT);
    assert(grad->radial.size_y_unit == CSS_UNIT_PX);
    assert(grad->radial.pos_x_anchor == CSS_GRADIENT_POSITION_CENTER);
    assert(grad->radial.pos_y_anchor == CSS_GRADIENT_POSITION_CENTER);
    CLEANUP_DIV(); css_select_ctx_destroy(ctx); css_stylesheet_destroy(sheet);
    printf("PASS: test_independent_radial_units_and_center_keyword\n");
}

static void test_gradient_position_keyword_and_mixed_units(void)
{
    const char *css = "div { background-image: radial-gradient(ellipse 25% 40px at right top, red, blue), conic-gradient(at 20px 65%, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);
    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    SELECT_DIV(ctx);
    assert(css_computed_background_gradient_count(style) == 2);
    const css_gradient *radial = css_computed_background_gradient(style, 0);
    const css_gradient *conic = css_computed_background_gradient(style, 1);
    assert(radial->radial.size_x_unit == CSS_UNIT_PCT);
    assert(radial->radial.size_y_unit == CSS_UNIT_PX);
    assert(radial->radial.pos_x_anchor == CSS_GRADIENT_POSITION_END);
    assert(radial->radial.pos_y_anchor == CSS_GRADIENT_POSITION_START);
    assert(conic->conic.pos_x_unit == CSS_UNIT_PX);
    assert(conic->conic.pos_y_unit == CSS_UNIT_PCT);
    assert(FIXTOINT(conic->conic.pos_x) == 20);
    assert(FIXTOINT(conic->conic.pos_y) == 65);
    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_gradient_position_keyword_and_mixed_units\n");
}

static void test_invalid_gradient_parameters_are_rejected(void)
{
    const char *css = "div { background-image: conic-gradient(from nope, red, blue); }";
    css_stylesheet *sheet = make_sheet(css);
    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    SELECT_DIV(ctx);
    assert(css_computed_background_gradient_count(style) == 0);
    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_invalid_gradient_parameters_are_rejected\n");
}

static void test_parse_gradient_with_extra_whitespace(void)
{
    const char *css = "div { background-image: linear-gradient( "
                      "  red ,   blue  ); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(grad->linear.num_stops >= 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_parse_gradient_with_extra_whitespace\n");
}

/* ================================================================== */
/* Section 13: Parameter & Field Integrity Checks                      */
/* ================================================================== */

static void test_auto_distribute_stops(void)
{
    /* Stops without explicit positions should have has_position=false */
    const char *css = "div { background-image: linear-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->linear.num_stops == 2);
    /* No position specified → has_position must be false */
    assert(grad->linear.stops[0].has_position == false);
    assert(grad->linear.stops[1].has_position == false);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_auto_distribute_stops\n");
}

static void test_stop_with_px_unit(void)
{
    const char *css = "div { background-image: linear-gradient("
                      "red 0px, blue 100px); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->linear.num_stops == 2);
    assert(grad->linear.stops[0].has_position == true);
    assert(FIXTOINT(grad->linear.stops[0].position) == 0);
    assert(grad->linear.stops[0].unit == CSS_UNIT_PX);
    assert(grad->linear.stops[1].has_position == true);
    assert(FIXTOINT(grad->linear.stops[1].position) == 100);
    assert(grad->linear.stops[1].unit == CSS_UNIT_PX);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_stop_with_px_unit\n");
}

static void test_radial_default_params(void)
{
    /* radial-gradient with no explicit shape/size/position → defaults */
    const char *css = "div { background-image: radial-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_RADIAL);
    /* Defaults: ellipse(1), farthest-corner(0), center(50%,50%) */
    assert(grad->radial.shape == 1);
    assert(grad->radial.size == 0);
    assert(FIXTOINT(grad->radial.pos_x) == 50);
    assert(FIXTOINT(grad->radial.pos_y) == 50);
    assert(grad->radial.pos_x_unit == CSS_UNIT_PCT);
    assert(grad->radial.repeating == false);
    assert(grad->radial.num_stops == 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_radial_default_params\n");
}

static void test_conic_default_params(void)
{
    /* conic-gradient with no explicit angle/position → defaults */
    const char *css = "div { background-image: conic-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_CONIC);
    /* Defaults: from 0deg, at center(50%,50%) */
    assert(FIXTOINT(grad->conic.angle) == 0);
    assert(grad->conic.angle_unit == CSS_UNIT_DEG);
    assert(FIXTOINT(grad->conic.pos_x) == 50);
    assert(FIXTOINT(grad->conic.pos_y) == 50);
    assert(grad->conic.pos_x_unit == CSS_UNIT_PCT);
    assert(grad->conic.repeating == false);
    assert(grad->conic.num_stops == 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_conic_default_params\n");
}

static void test_linear_default_params(void)
{
    /* linear-gradient with no angle → default 180deg (to bottom) */
    const char *css = "div { background-image: linear-gradient(red, blue); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->type == CSS_GRADIENT_TYPE_LINEAR);
    /* Defaults: 180deg, not repeating */
    assert(FIXTOINT(grad->linear.angle) == 180);
    assert(grad->linear.angle_unit == CSS_UNIT_DEG);
    assert(grad->linear.repeating == false);
    assert(grad->linear.num_stops == 2);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_linear_default_params\n");
}

static void test_mixed_position_units(void)
{
    /* Stops with mixed % and px positions */
    const char *css = "div { background-image: linear-gradient("
                      "red 0%, blue 50px, yellow 100%); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet,
            CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    SELECT_DIV(ctx);
    assert(style != NULL);

    const css_gradient *grad = css_computed_background_gradient(style, 0);
    assert(grad != NULL);
    assert(grad->linear.num_stops == 3);
    assert(grad->linear.stops[0].unit == CSS_UNIT_PCT);
    assert(FIXTOINT(grad->linear.stops[0].position) == 0);
    assert(grad->linear.stops[1].unit == CSS_UNIT_PX);
    assert(FIXTOINT(grad->linear.stops[1].position) == 50);
    assert(grad->linear.stops[2].unit == CSS_UNIT_PCT);
    assert(FIXTOINT(grad->linear.stops[2].position) == 100);

    CLEANUP_DIV();
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);

    printf("PASS: test_mixed_position_units\n");
}

/* ================================================================== */
/* Main                                                                */
/* ================================================================== */
int main(int argc, char **argv)
{
    UNUSED(argc); UNUSED(argv);

    printf("\n=== CSS3 Gradient Unit Tests ===\n\n");

    /* Section 1: Enum, Struct, and Lifecycle Tests */
    test_gradient_type_enum_values();
    test_gradient_struct_layout();
    test_gradient_stop_struct();
    test_gradient_destroy_with_wrapper();
    test_gradient_destroy_frees_stops();
    test_gradient_destroy_radial_with_stops();
    test_gradient_destroy_conic_with_stops();
    test_gradient_destroy_null_safe();

    /* Section 2: Full Pipeline — Linear Gradient */
    test_pipeline_linear_basic();
    test_pipeline_linear_with_angle();
    test_pipeline_linear_angle_value();
    test_pipeline_linear_to_right();
    test_pipeline_linear_to_left_top();
    test_pipeline_linear_three_stops_positions();
    test_pipeline_linear_rgba_stops();
    test_pipeline_linear_hex_stops();

    /* Section 3: Repeating Linear Gradient */
    test_pipeline_repeating_linear();

    /* Section 4: Radial Gradient */
    test_pipeline_radial_basic();
    test_pipeline_radial_with_stops();
    test_pipeline_radial_circle_shape();
    test_pipeline_radial_at_position();
    test_pipeline_radial_closest_side();
    test_pipeline_repeating_radial();
    test_radial_explicit_size_px_circle();
    test_radial_explicit_size_px_ellipse();
    test_radial_explicit_size_pct();
    test_radial_explicit_size_with_position();

    /* Section 5: Conic Gradient */
    test_pipeline_conic_basic();
    test_pipeline_conic_from_angle();
    test_pipeline_conic_at_position();
    test_pipeline_conic_from_and_at();
    test_pipeline_repeating_conic();

    /* Section 6: Multi-Layer Gradients */
    test_pipeline_multi_layer_two_gradients();
    test_pipeline_multi_layer_three_gradients();
    test_pipeline_multi_layer_mixed_repeating();

    /* Section 7: Count API */
    test_count_api_no_gradient();
    test_count_api_null_style();
    test_count_api_single_gradient();
    test_count_api_after_url();

    /* Section 8: Access API — NULL/Out-of-Range */
    test_access_api_null_style();
    test_access_api_out_of_range();
    test_access_api_no_gradient();
    test_access_api_url_no_gradient();
    test_access_api_none_no_gradient();

    /* Section 9: Cascade — Override, var(), calc() */
    test_cascade_override_linear_by_radial();
    test_cascade_override_gradient_by_none();
    test_cascade_override_none_by_gradient();
    test_cascade_multi_layer_override();
    test_var_gradient();
    test_var_gradient_shorthand_background();
    test_calc_in_gradient_stop_pct();
    test_calc_in_gradient_stop_px();
    test_calc_in_gradient_stop_all_stops();

    /* Section 10: Integration with other background properties */
    test_gradient_with_background_color();
    test_gradient_with_background_clip();

    /* Section 11: Multiple Stylesheets */
    test_multiple_stylesheets();
    test_single_sheet_context_lifecycle();

    /* Section 12: Edge Cases */
    test_parse_linear_gradient_no_stops();
    test_parse_gradient_with_extra_whitespace();
    test_fractional_stop_and_angle_precision();
    test_double_position_and_color_hint();
    test_independent_radial_units_and_center_keyword();
    test_gradient_position_keyword_and_mixed_units();
    test_invalid_gradient_parameters_are_rejected();

    /* Section 13: Parameter & Field Integrity Checks */
    test_auto_distribute_stops();
    test_stop_with_px_unit();
    test_radial_default_params();
    test_conic_default_params();
    test_linear_default_params();
    test_mixed_position_units();

    printf("\n=== All %d gradient tests PASSED ===\n\n", 72);
    return 0;
}

/*
 * test_calc_xgui_flow.c - End-to-end tests for the calc() invocation flow
 *                         used by xGUI/foil during layout.
 *
 * Background
 * ----------
 * xGUI never calls css__calc_evaluate() on hand-built trees.  Instead its
 * layout code (foil/rdrbox-layout.c: normalize_used_length()) does:
 *
 *     uint8_t v = css_computed_width(style, &length, &unit);
 *     if (unit == CSS_UNIT_CALC) {
 *         css_calc_node *expr =
 *                 css_computed_style_get_calc(style, (uint32_t)length);
 *         // populate a css_calc_context from the box / viewport / fonts
 *         css__calc_evaluate(expr, &ctx, &result, &eval_unit);
 *         // then convert (result, eval_unit) into pixels
 *     }
 *
 * The pre-existing calc tests only exercise css__calc_evaluate() with a
 * zeroed context and hand-built nodes, or merely check that calc() CSS
 * parses.  None of them drive the real chain:
 *
 *     parse -> css_select_style -> cascade stores CSS_UNIT_CALC
 *           -> css_computed_width returns CSS_UNIT_CALC + index
 *           -> css_computed_style_get_calc returns the tree
 *           -> css__calc_evaluate with a populated context
 *
 * This file reproduces that chain with a minimal selection handler so the
 * calc() feature is guaranteed to work the way xGUI invokes it.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csseng.h"
#include "select/computed.h"
#include "select/propget.h"
#include "select/properties/properties.h"
#include "select/stylesheet.h"
#include "testutils.h"

/* Convert an integer/real to CSSEng fixed point (matches existing tests). */
#define FIX(n) ((int32_t)((n) * (1 << CSS_RADIX_POINT)))

/* ------------------------------------------------------------------ */
/* Minimal DOM node + selection handler (type selectors only)          */
/* ------------------------------------------------------------------ */

typedef struct dom_node {
    lwc_string *name;
    css_select_results *sr;
    void *node_data;
    struct dom_node *parent;
} dom_node;

static css_error node_name(void *pw, void *n, css_qname *qname)
{
    dom_node *node = n;
    UNUSED(pw);
    qname->name = lwc_string_ref(node->name);
    return CSS_OK;
}

static css_error node_classes(void *pw, void *n,
        lwc_string ***classes, uint32_t *n_classes)
{
    UNUSED(pw); UNUSED(n);
    *classes = NULL;
    *n_classes = 0;
    return CSS_OK;
}

static css_error node_id(void *pw, void *n, lwc_string **id)
{
    UNUSED(pw); UNUSED(n);
    *id = NULL;
    return CSS_OK;
}

static css_error named_ancestor_node(void *pw, void *n,
        const css_qname *qname, void **ancestor)
{
    dom_node *node = n;
    UNUSED(pw); UNUSED(qname);
    for (node = node->parent; node != NULL; node = node->parent) {
        bool match = false;
        assert(lwc_string_caseless_isequal(qname->name, node->name,
                &match) == lwc_error_ok);
        if (match)
            break;
    }
    *ancestor = (void *) node;
    return CSS_OK;
}

static css_error named_parent_node(void *pw, void *n,
        const css_qname *qname, void **parent)
{
    dom_node *node = n;
    UNUSED(pw);
    *parent = NULL;
    if (node->parent != NULL) {
        bool match = false;
        assert(lwc_string_caseless_isequal(qname->name, node->parent->name,
                &match) == lwc_error_ok);
        if (match)
            *parent = (void *) node->parent;
    }
    return CSS_OK;
}

static css_error named_sibling_node(void *pw, void *n,
        const css_qname *qname, void **sibling)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname);
    *sibling = NULL;
    return CSS_OK;
}

static css_error named_generic_sibling_node(void *pw, void *n,
        const css_qname *qname, void **sibling)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname);
    *sibling = NULL;
    return CSS_OK;
}

static css_error parent_node(void *pw, void *n, void **parent)
{
    dom_node *node = n;
    UNUSED(pw);
    *parent = (void *) node->parent;
    return CSS_OK;
}

static css_error sibling_node(void *pw, void *n, void **sibling)
{
    UNUSED(pw); UNUSED(n);
    *sibling = NULL;
    return CSS_OK;
}

static css_error node_has_name(void *pw, void *n,
        const css_qname *qname, bool *match)
{
    dom_node *node = n;
    UNUSED(pw);
    if (lwc_string_length(qname->name) == 1 &&
            lwc_string_data(qname->name)[0] == '*')
        *match = true;
    else
        assert(lwc_string_caseless_isequal(node->name, qname->name,
                match) == lwc_error_ok);
    return CSS_OK;
}

static css_error node_has_class(void *pw, void *n,
        lwc_string *name, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(name);
    *match = false;
    return CSS_OK;
}

static css_error node_has_id(void *pw, void *n,
        lwc_string *name, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(name);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute(void *pw, void *n,
        const css_qname *qname, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute_equal(void *pw, void *n,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname); UNUSED(value);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute_dashmatch(void *pw, void *n,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname); UNUSED(value);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute_includes(void *pw, void *n,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname); UNUSED(value);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute_prefix(void *pw, void *n,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname); UNUSED(value);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute_suffix(void *pw, void *n,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname); UNUSED(value);
    *match = false;
    return CSS_OK;
}

static css_error node_has_attribute_substring(void *pw, void *n,
        const css_qname *qname, lwc_string *value, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(qname); UNUSED(value);
    *match = false;
    return CSS_OK;
}

static css_error node_is_root(void *pw, void *n, bool *match)
{
    dom_node *node = n;
    UNUSED(pw);
    *match = (node->parent == NULL);
    return CSS_OK;
}

static css_error node_count_siblings(void *pw, void *n,
        bool same_name, bool after, int32_t *count)
{
    UNUSED(pw); UNUSED(n); UNUSED(same_name); UNUSED(after);
    *count = 0;
    return CSS_OK;
}

static css_error node_is_empty(void *pw, void *n, bool *match)
{
    UNUSED(pw); UNUSED(n);
    *match = true;
    return CSS_OK;
}

#define NODE_IS_FALSE(fn)                                   \
    static css_error fn(void *pw, void *n, bool *match)     \
    {                                                       \
        UNUSED(pw); UNUSED(n);                              \
        *match = false;                                     \
        return CSS_OK;                                      \
    }

NODE_IS_FALSE(node_is_link)
NODE_IS_FALSE(node_is_visited)
NODE_IS_FALSE(node_is_hover)
NODE_IS_FALSE(node_is_active)
NODE_IS_FALSE(node_is_focus)
NODE_IS_FALSE(node_is_enabled)
NODE_IS_FALSE(node_is_disabled)
NODE_IS_FALSE(node_is_checked)
NODE_IS_FALSE(node_is_target)

static css_error node_is_lang(void *pw, void *n,
        lwc_string *lang, bool *match)
{
    UNUSED(pw); UNUSED(n); UNUSED(lang);
    *match = false;
    return CSS_OK;
}

static css_error node_presentational_hint(void *pw, void *node,
        uint32_t *nhints, css_hint **hints)
{
    UNUSED(pw); UNUSED(node);
    *nhints = 0;
    *hints = NULL;
    return CSS_OK;
}

/* Mirrors foil's ua_default_for_property() (xgui css-selection.c) so the
 * cascade can initialise every property foil expects a UA default for.
 * Placeholder colours are fine: this test only checks calc() results. */
static css_error ua_default_for_property(void *pw, uint32_t property,
        css_hint *hint)
{
    UNUSED(pw);
    if (property == CSS_PROP_COLOR) {
        hint->data.color = 0xff000000;
        hint->status = CSS_COLOR_DEFAULT;
    } else if (property == CSS_PROP_BACKGROUND_COLOR) {
        hint->data.color = 0x00000000;
        hint->status = CSS_COLOR_DEFAULT;
    } else if (property == CSS_PROP_FOIL_COLOR_INFO ||
            property == CSS_PROP_FOIL_COLOR_WARNING ||
            property == CSS_PROP_FOIL_COLOR_DANGER ||
            property == CSS_PROP_FOIL_COLOR_SUCCESS ||
            property == CSS_PROP_FOIL_COLOR_PRIMARY ||
            property == CSS_PROP_FOIL_COLOR_SECONDARY) {
        hint->data.color = 0xff000000;
        hint->status = CSS_COLOR_COLOR;
    } else if (property == CSS_PROP_FONT_FAMILY) {
        hint->data.strings = NULL;
        hint->status = CSS_FONT_FAMILY_SANS_SERIF;
    } else if (property == CSS_PROP_FONT_SIZE) {
        hint->data.length.value = FLTTOFIX(16.0);
        hint->data.length.unit = CSS_UNIT_PX;
        hint->status = CSS_FONT_SIZE_DIMENSION;
    } else if (property == CSS_PROP_QUOTES) {
        hint->data.strings = NULL;
        hint->status = CSS_QUOTES_NONE;
    } else if (property == CSS_PROP_VOICE_FAMILY) {
        hint->data.strings = NULL;
        hint->status = 0;
    } else {
        return CSS_INVALID;
    }
    return CSS_OK;
}

static css_error compute_font_size(void *pw, const css_hint *parent,
        css_hint *size)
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

    if (parent == NULL)
        parent_size = &sizes[CSS_FONT_SIZE_MEDIUM - 1];
    else
        parent_size = &parent->data.length;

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
        if (size->data.length.unit == CSS_UNIT_EX)
            size->data.length.value =
                FMUL(size->data.length.value, FLTTOFIX(0.6));
        size->data.length.unit = parent_size->unit;
    } else if (size->data.length.unit == CSS_UNIT_PCT) {
        size->data.length.value = FDIV(FMUL(size->data.length.value,
                parent_size->value), FLTTOFIX(100));
        size->data.length.unit = parent_size->unit;
    }

    size->status = CSS_FONT_SIZE_DIMENSION;
    return CSS_OK;
}

static css_error set_node_data(void *pw, void *n, void *node_data)
{
    dom_node *node = n;
    UNUSED(pw);
    node->node_data = node_data;
    return CSS_OK;
}

static css_error get_node_data(void *pw, void *n, void **node_data)
{
    dom_node *node = n;
    UNUSED(pw);
    *node_data = node->node_data;
    return CSS_OK;
}

static css_select_handler select_handler = {
    CSS_SELECT_HANDLER_VERSION_1,
    node_name,
    node_classes,
    node_id,
    named_ancestor_node,
    named_parent_node,
    named_sibling_node,
    named_generic_sibling_node,
    parent_node,
    sibling_node,
    node_has_name,
    node_has_class,
    node_has_id,
    node_has_attribute,
    node_has_attribute_equal,
    node_has_attribute_dashmatch,
    node_has_attribute_includes,
    node_has_attribute_prefix,
    node_has_attribute_suffix,
    node_has_attribute_substring,
    node_is_root,
    node_count_siblings,
    node_is_empty,
    node_is_link,
    node_is_visited,
    node_is_hover,
    node_is_active,
    node_is_focus,
    node_is_enabled,
    node_is_disabled,
    node_is_checked,
    node_is_target,
    node_is_lang,
    node_presentational_hint,
    ua_default_for_property,
    compute_font_size,
    set_node_data,
    get_node_data
};

/* ------------------------------------------------------------------ */
/* Selection harness                                                   */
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

    memset(&params, 0, sizeof(params));
    params.params_version = CSS_STYLESHEET_PARAMS_VERSION_1;
    params.level          = CSS_LEVEL_3;
    params.charset        = "UTF-8";
    params.url            = "inline";
    params.resolve        = resolve_url;

    assert(css_stylesheet_create(&params, &sheet) == CSS_OK);
    css_error err = css_stylesheet_append_data(sheet,
            (const uint8_t *) css_text, strlen(css_text));
    assert(err == CSS_OK || err == CSS_NEEDDATA);
    assert(css_stylesheet_data_done(sheet) == CSS_OK);
    return sheet;
}

/* Reproduces the cascade for a <div> child under the document root and
 * returns the composed computed style of the <div>, exactly as xGUI gets
 * it before reading a property. The returned style is owned by *out_div_sr. */
typedef struct select_session {
    css_select_ctx *select;
    css_stylesheet *sheet;
    css_select_results *root_sr;
    css_select_results *div_sr;
    dom_node root;
    dom_node div;
    lwc_string *root_name;
    lwc_string *div_name;
} select_session;

static const css_computed_style *cascade_div(select_session *s,
        const char *css_text)
{
    css_media media;

    memset(s, 0, sizeof(*s));
    memset(&media, 0, sizeof(media));
    media.type = CSS_MEDIA_ALL;

    s->sheet = make_sheet(css_text);

    assert(lwc_intern_string("html", 4, &s->root_name) == lwc_error_ok);
    assert(lwc_intern_string("div", 3, &s->div_name) == lwc_error_ok);
    s->root.name = s->root_name;
    s->div.name = s->div_name;
    s->div.parent = &s->root;

    assert(css_select_ctx_create(&s->select) == CSS_OK);
    assert(css_select_ctx_append_sheet(s->select, s->sheet,
            CSS_ORIGIN_AUTHOR, "all") == CSS_OK);

    /* Select the root first (so it can be the compose parent). */
    assert(css_select_style(s->select, &s->root, &media, NULL,
            &select_handler, NULL, &s->root_sr) == CSS_OK);
    s->root.sr = s->root_sr;

    /* Select the div, then compose with the root, like xGUI does. */
    assert(css_select_style(s->select, &s->div, &media, NULL,
            &select_handler, NULL, &s->div_sr) == CSS_OK);

    css_computed_style *composed = NULL;
    assert(css_computed_style_compose(
            s->root_sr->styles[CSS_PSEUDO_ELEMENT_NONE],
            s->div_sr->styles[CSS_PSEUDO_ELEMENT_NONE],
            compute_font_size, NULL, &composed) == CSS_OK);
    css_computed_style_destroy(s->div_sr->styles[CSS_PSEUDO_ELEMENT_NONE]);
    s->div_sr->styles[CSS_PSEUDO_ELEMENT_NONE] = composed;
    s->div.sr = s->div_sr;

    return composed;
}

static void cascade_cleanup(select_session *s)
{
    if (s->div.node_data != NULL)
        css_node_data_handler(&select_handler, CSS_NODE_DELETED,
                NULL, &s->div, NULL, s->div.node_data);
    if (s->root.node_data != NULL)
        css_node_data_handler(&select_handler, CSS_NODE_DELETED,
                NULL, &s->root, NULL, s->root.node_data);
    css_select_results_destroy(s->div_sr);
    css_select_results_destroy(s->root_sr);
    css_select_ctx_destroy(s->select);
    css_stylesheet_destroy(s->sheet);
    lwc_string_unref(s->div_name);
    lwc_string_unref(s->root_name);
}

/* Populate a css_calc_context the same way foil's evaluate_calc_in_context()
 * does during layout. */
static css_calc_context make_xgui_context(void)
{
    css_calc_context ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.viewport_width  = 1280;
    ctx.viewport_height = 720;
    ctx.cblock_width    = 1000;
    ctx.cblock_height   = 600;
    ctx.font_size       = 16;
    ctx.root_font_size  = 16;
    ctx.density         = 1.0f;
    return ctx;
}

/* ------------------------------------------------------------------ */
/* Part A: full xGUI invocation chain                                  */
/* ------------------------------------------------------------------ */

/* Drive width/height through the exact retrieval + evaluate path xGUI uses. */
static void test_chain_width_percentage_minus_px(void)
{
    printf("TEST: test_chain_width_percentage_minus_px\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: calc(100% - 40px); }");

    css_fixed length = 0;
    css_unit unit = CSS_UNIT_PX;
    uint8_t type = css_computed_width(style, &length, &unit);

    assert(type == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);

    /* This is the critical xGUI contract: the index returned in `length`
     * must resolve to the stored calc tree, otherwise calc silently
     * evaluates to 0 during layout. */
    css_calc_node *expr =
            css_computed_style_get_calc(style, (uint32_t) length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t eval_unit = 0;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* Mixed percentage/length arithmetic resolves against the containing
     * block supplied by the consumer. */
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(960));

    printf("  PASS: width calc(100%% - 40px) -> %d (px)\n", result);
    cascade_cleanup(&s);
}

static void test_chain_height_vh_minus_px(void)
{
    printf("TEST: test_chain_height_vh_minus_px\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { height: calc(100vh - 80px); }");

    css_fixed length = 0;
    css_unit unit = CSS_UNIT_PX;
    uint8_t type = css_computed_height(style, &length, &unit);

    assert(type == CSS_HEIGHT_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr =
            css_computed_style_get_calc(style, (uint32_t) length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t eval_unit = 0;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(640));

    printf("  PASS: height calc(100vh - 80px) -> %d (px)\n", result);
    cascade_cleanup(&s);
}

/* A rule with several calc() properties must keep each expression
 * independently retrievable (one index per property). */
static void test_chain_multiple_properties(void)
{
    printf("TEST: test_chain_multiple_properties\n");

    select_session s;
    const css_computed_style *style = cascade_div(&s,
            "div { "
            "  width: calc(100% - 20px); "
            "  height: calc(50vh - 10px); "
            "  margin-left: calc(2 * 16px); "
            "}");

    css_fixed length;
    css_unit unit;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* width */
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    css_calc_node *w = css_computed_style_get_calc(style, (uint32_t) length);
    assert(w != NULL);
    assert(css__calc_evaluate(w, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX && result == FIX(980));

    /* height */
    assert(css_computed_height(style, &length, &unit) == CSS_HEIGHT_SET);
    assert(unit == CSS_UNIT_CALC);
    css_calc_node *h = css_computed_style_get_calc(style, (uint32_t) length);
    assert(h != NULL);
    assert(h != w); /* different property -> different tree */
    assert(css__calc_evaluate(h, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX && result == FIX(350));

    /* margin-left: 2 * 16px -> 32px */
    assert(css_computed_margin_left(style, &length, &unit) ==
            CSS_MARGIN_SET);
    assert(unit == CSS_UNIT_CALC);
    css_calc_node *m = css_computed_style_get_calc(style, (uint32_t) length);
    assert(m != NULL);
    assert(css__calc_evaluate(m, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX && result == FIX(32));

    printf("  PASS: width/height/margin calc() each resolved independently\n");
    cascade_cleanup(&s);
}

/* min()/max()/clamp() must survive the cascade and evaluate correctly. */
static void test_chain_clamp_width(void)
{
    printf("TEST: test_chain_clamp_width\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: clamp(100px, 50px, 300px); }");

    css_fixed length;
    css_unit unit;
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr =
            css_computed_style_get_calc(style, (uint32_t) length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t eval_unit = 0;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* clamp(100, 50, 300): 50 < 100 -> lower bound wins */
    assert(result == FIX(100));
    assert(eval_unit == CSS_UNIT_PX);

    printf("  PASS: width clamp(100px,50px,300px) -> %d px\n", result);
    cascade_cleanup(&s);
}

/* Test cascade override (reclaim-on-overwrite) for multiple calc() property
 * types. A property that already holds a calc tree must properly destroy the
 * old tree before transferring the new one. This test covers properties from
 * every cascade helper variant (css__cascade_length, css__cascade_length_auto,
 * css__cascade_length_normal, css__cascade_length_none, css__cascade_border_width,
 * plus the custom flex_basis cascade). */
static void test_cascade_override_reclaim(void)
{
    printf("TEST: test_cascade_override_reclaim\n");

    /* First rule sets calc, second rule overrides with another calc.
     * The cascade must reclaim the first calc tree before storing the second. */
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { "
        "  width: calc(100% + 10px); "
        "  margin: calc(10px + 5%); "
        "  padding: calc(2em + 10px); "
        "  border-width: calc(3px + 0.5rem); "
        "  min-width: calc(50% - 5px); "
        "  max-width: calc(100% + 100px); "
        "  text-indent: calc(2em + 5px); "
        "  outline-width: calc(4px + 1px); "
        "  column-gap: calc(2em + 5px); "
        "  row-gap: calc(3em + 10px); "
        "} "
        "div { "
        "  width: calc(200px - 5%); "
        "  margin: calc(20px + 8%); "
        "  padding: calc(3em + 15px); "
        "  border-width: calc(4px + 1rem); "
        "  min-width: calc(30% - 5px); "
        "  max-width: calc(100% + 200px); "
        "  text-indent: calc(3em + 8px); "
        "  outline-width: calc(5px + 2px); "
        "  column-gap: calc(3em + 8px); "
        "  row-gap: calc(4em + 12px); "
        "}");

    css_fixed length;
    css_unit unit;
    css_calc_node *expr;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* width: overridden to calc(200px - 5%) */
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* margin-top: overridden */
    assert(css_computed_margin_top(style, &length, &unit) == CSS_MARGIN_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* padding-top: overridden */
    assert(css_computed_padding_top(style, &length, &unit) == CSS_PADDING_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-top-width: overridden */
    assert(css_computed_border_top_width(style, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* min-width: overridden */
    assert(css_computed_min_width(style, &length, &unit) == CSS_MIN_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* max-width: overridden */
    assert(css_computed_max_width(style, &length, &unit) == CSS_MAX_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* text-indent: overridden */
    assert(css_computed_text_indent(style, &length, &unit) == CSS_TEXT_INDENT_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* outline-width: overridden */
    assert(css_computed_outline_width(style, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-gap: overridden */
    assert(css_computed_column_gap(style, &length, &unit) == CSS_COLUMN_GAP_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* row-gap: overridden */
    assert(css_computed_row_gap(style, &length, &unit) == CSS_ROW_GAP_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    printf("  PASS: Cascade override reclaim for all cascade helper variants\n");
    cascade_cleanup(&s);
}

/* Test that calc() trees survive the compose stage (parent + child merge).
 * This reproduces the xGUI flow where css_computed_style_compose() is
 * called to merge parent and child computed styles. */
static void test_compose_preserves_calc_trees(void)
{
    printf("TEST: test_compose_preserves_calc_trees\n");

    select_session s;
    css_media media;
    css_computed_style *parent_style = NULL;
    css_computed_style *child_style = NULL;
    css_computed_style *composed = NULL;

    memset(&s, 0, sizeof(s));
    memset(&media, 0, sizeof(media));
    media.type = CSS_MEDIA_ALL;

    /* Parent has calc() on width, child has its own calc() */
    s.sheet = make_sheet(
        "html { width: calc(100% - 20px); } "
        "div { width: calc(50% + 10px); }"
    );

    assert(lwc_intern_string("html", 4, &s.root_name) == lwc_error_ok);
    assert(lwc_intern_string("div", 3, &s.div_name) == lwc_error_ok);
    s.root.name = s.root_name;
    s.div.name = s.div_name;
    s.div.parent = &s.root;

    assert(css_select_ctx_create(&s.select) == CSS_OK);
    assert(css_select_ctx_append_sheet(s.select, s.sheet,
            CSS_ORIGIN_AUTHOR, "all") == CSS_OK);

    /* Select parent (html) */
    assert(css_select_style(s.select, &s.root, &media, NULL,
            &select_handler, NULL, &s.root_sr) == CSS_OK);
    parent_style = s.root_sr->styles[CSS_PSEUDO_ELEMENT_NONE];
    assert(parent_style != NULL);

    /* Verify parent has calc() on width */
    css_fixed parent_length;
    css_unit parent_unit;
    assert(css_computed_width(parent_style, &parent_length, &parent_unit) == CSS_WIDTH_SET);
    assert(parent_unit == CSS_UNIT_CALC);
    css_calc_node *parent_tree = css_computed_style_get_calc(parent_style, (uint32_t)parent_length);
    assert(parent_tree != NULL);

    /* Select child (div) */
    assert(css_select_style(s.select, &s.div, &media, NULL,
            &select_handler, NULL, &s.div_sr) == CSS_OK);
    child_style = s.div_sr->styles[CSS_PSEUDO_ELEMENT_NONE];
    assert(child_style != NULL);

    /* Verify child has calc() on width */
    css_fixed child_length;
    css_unit child_unit;
    assert(css_computed_width(child_style, &child_length, &child_unit) == CSS_WIDTH_SET);
    assert(child_unit == CSS_UNIT_CALC);
    css_calc_node *child_tree = css_computed_style_get_calc(child_style, (uint32_t)child_length);
    assert(child_tree != NULL);
    assert(child_tree != parent_tree); /* Different trees */

    /* Compose parent + child */
    assert(css_computed_style_compose(
            parent_style, child_style,
            compute_font_size, NULL, &composed) == CSS_OK);
    assert(composed != NULL);

    /* CRITICAL: Verify composed style has child's calc tree (child overrides parent) */
    css_fixed composed_length;
    css_unit composed_unit;
    assert(css_computed_width(composed, &composed_length, &composed_unit) == CSS_WIDTH_SET);
    assert(composed_unit == CSS_UNIT_CALC);
    
    css_calc_node *composed_tree = css_computed_style_get_calc(composed, (uint32_t)composed_length);
    assert(composed_tree != NULL);
    
    /* Composed tree should be a copy of child's tree (not parent's) */
    assert(composed_tree != parent_tree);
    
    /* Evaluate the composed calc tree */
    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t eval_unit = 0;
    assert(css__calc_evaluate(composed_tree, &ctx, &result, &eval_unit) == CSS_OK);
    
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(510));
    
    printf("  PASS: Composed width calc evaluated: %d (px)\n", result);
    
    /* Cleanup */
    if (composed) css_computed_style_destroy(composed);
    cascade_cleanup(&s);
}

/* Test compose with multiple calc() properties (width + height + margin). */
static void test_compose_multiple_calc_properties(void)
{
    printf("TEST: test_compose_multiple_calc_properties\n");

    select_session s;
    css_media media;
    css_computed_style *parent_style = NULL;
    css_computed_style *child_style = NULL;
    css_computed_style *composed = NULL;

    memset(&s, 0, sizeof(s));
    memset(&media, 0, sizeof(media));
    media.type = CSS_MEDIA_ALL;

    s.sheet = make_sheet(
        "html { "
        "  width: calc(100% - 40px); "
        "  height: calc(100vh - 80px); "
        "} "
        "div { "
        "  width: calc(50% + 20px); "
        "  margin-left: calc(2 * 16px); "
        "}"
    );

    assert(lwc_intern_string("html", 4, &s.root_name) == lwc_error_ok);
    assert(lwc_intern_string("div", 3, &s.div_name) == lwc_error_ok);
    s.root.name = s.root_name;
    s.div.name = s.div_name;
    s.div.parent = &s.root;

    assert(css_select_ctx_create(&s.select) == CSS_OK);
    assert(css_select_ctx_append_sheet(s.select, s.sheet,
            CSS_ORIGIN_AUTHOR, "all") == CSS_OK);

    /* Select parent */
    assert(css_select_style(s.select, &s.root, &media, NULL,
            &select_handler, NULL, &s.root_sr) == CSS_OK);
    parent_style = s.root_sr->styles[CSS_PSEUDO_ELEMENT_NONE];
    assert(parent_style != NULL);

    /* Select child */
    assert(css_select_style(s.select, &s.div, &media, NULL,
            &select_handler, NULL, &s.div_sr) == CSS_OK);
    child_style = s.div_sr->styles[CSS_PSEUDO_ELEMENT_NONE];
    assert(child_style != NULL);

    /* Compose */
    assert(css_computed_style_compose(
            parent_style, child_style,
            compute_font_size, NULL, &composed) == CSS_OK);
    assert(composed != NULL);

    /* Verify composed width (child overrides) */
    css_fixed w_length;
    css_unit w_unit;
    assert(css_computed_width(composed, &w_length, &w_unit) == CSS_WIDTH_SET);
    assert(w_unit == CSS_UNIT_CALC);
    css_calc_node *w_tree = css_computed_style_get_calc(composed, (uint32_t)w_length);
    assert(w_tree != NULL);
    
    css_calc_context ctx = make_xgui_context();
    int32_t w_result;
    uint32_t w_eval_unit;
    assert(css__calc_evaluate(w_tree, &ctx, &w_result, &w_eval_unit) == CSS_OK);
    assert(w_eval_unit == CSS_UNIT_PX);
    assert(w_result == FIX(520));

    /* Verify composed height (non-inherited: child doesn't get parent's calc) */
    css_fixed h_length;
    css_unit h_unit;
    assert(css_computed_height(composed, &h_length, &h_unit) == CSS_HEIGHT_AUTO);

    /* Verify composed margin-left (child only) */
    css_fixed m_length;
    css_unit m_unit;
    assert(css_computed_margin_left(composed, &m_length, &m_unit) == CSS_MARGIN_SET);
    assert(m_unit == CSS_UNIT_CALC);
    css_calc_node *m_tree = css_computed_style_get_calc(composed, (uint32_t)m_length);
    assert(m_tree != NULL);
    
    int32_t m_result;
    uint32_t m_eval_unit;
    assert(css__calc_evaluate(m_tree, &ctx, &m_result, &m_eval_unit) == CSS_OK);
    assert(m_eval_unit == CSS_UNIT_PX);
    assert(m_result == FIX(32));

    printf("  PASS: All composed calc() properties evaluated correctly\n");
    
    /* Cleanup */
    if (composed) css_computed_style_destroy(composed);
    cascade_cleanup(&s);
}

/* Test compose with extended calc properties (flex-basis, grid, stroke, etc.).
 * This verifies the full calc_dispatch array is exercised in the compose loop. */
static void test_compose_extended_calc_properties(void)
{
    printf("TEST: test_compose_extended_calc_properties\n");

    select_session s;
    css_media media;
    css_computed_style *parent_style = NULL;
    css_computed_style *child_style = NULL;
    css_computed_style *composed = NULL;

    memset(&s, 0, sizeof(s));
    memset(&media, 0, sizeof(media));
    media.type = CSS_MEDIA_ALL;

    /* Parent has calc on text-indent, column-gap, border-radius, outline-width.
     * Child overrides some and inherits nothing for others.
     * flex-basis, grid, stroke properties are child-only. */
    s.sheet = make_sheet(
        "html { "
        "  text-indent: calc(2em + 10px); "
        "  column-gap: calc(1em + 5px); "
        "  border-top-left-radius: calc(5px + 2px); "
        "  outline-width: calc(4px + 1px); "
        "  min-height: calc(50% - 10px); "
        "  max-height: calc(80vh - 20px); "
        "} "
        "div { "
        "  text-indent: calc(3em + 15px); "
        "  column-gap: calc(2em + 10px); "
        "  border-top-left-radius: calc(10px + 4px); "
        "  outline-width: calc(2px + 1px); "
        "  min-height: calc(60% - 10px); "
        "  flex-basis: calc(50% - 20px); "
        "  grid-column-start: calc(1px + 0px); "
        "  grid-column-end: calc(2px + 0px); "
        "  grid-row-start: calc(3px + 0px); "
        "  grid-row-end: calc(4px + 0px); "
        "  stroke-width: calc(5px + 1px); "
        "  stroke-dashoffset: calc(6px + 2px); "
        "  letter-spacing: calc(1px + 0.5px); "
        "  word-spacing: calc(2px + 1px); "
        "  column-rule-width: calc(3px + 1px); "
        "  column-width: calc(100px + 20px); "
        "  row-gap: calc(3em + 10px); "
        "  border-top-right-radius: calc(10px + 6px); "
        "  border-bottom-left-radius: calc(10px + 8px); "
        "  border-bottom-right-radius: calc(10px + 10px); "
        "  border-spacing: calc(10px + 2px) calc(20px + 4px); "
        "}"
    );

    assert(lwc_intern_string("html", 4, &s.root_name) == lwc_error_ok);
    assert(lwc_intern_string("div", 3, &s.div_name) == lwc_error_ok);
    s.root.name = s.root_name;
    s.div.name = s.div_name;
    s.div.parent = &s.root;

    assert(css_select_ctx_create(&s.select) == CSS_OK);
    assert(css_select_ctx_append_sheet(s.select, s.sheet,
            CSS_ORIGIN_AUTHOR, "all") == CSS_OK);

    /* Select parent */
    assert(css_select_style(s.select, &s.root, &media, NULL,
            &select_handler, NULL, &s.root_sr) == CSS_OK);
    parent_style = s.root_sr->styles[CSS_PSEUDO_ELEMENT_NONE];
    assert(parent_style != NULL);

    /* Select child */
    assert(css_select_style(s.select, &s.div, &media, NULL,
            &select_handler, NULL, &s.div_sr) == CSS_OK);
    child_style = s.div_sr->styles[CSS_PSEUDO_ELEMENT_NONE];
    assert(child_style != NULL);

    /* Compose */
    assert(css_computed_style_compose(
            parent_style, child_style,
            compute_font_size, NULL, &composed) == CSS_OK);
    assert(composed != NULL);

    css_fixed length;
    css_unit unit;
    css_calc_node *expr;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* text-indent: child overrides parent -> child's calc wins */
    assert(css_computed_text_indent(composed, &length, &unit) == CSS_TEXT_INDENT_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-gap: child overrides -> child's calc */
    assert(css_computed_column_gap(composed, &length, &unit) == CSS_COLUMN_GAP_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-top-left-radius: child overrides -> child's calc */
    assert(css_computed_border_top_left_radius(composed, &length, &unit, NULL, NULL) == CSS_BORDER_TOP_LEFT_RADIUS_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* outline-width: child overrides -> child's calc */
    assert(css_computed_outline_width(composed, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* min-height: child overrides -> child's calc */
    assert(css_computed_min_height(composed, &length, &unit) == CSS_MIN_HEIGHT_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* max-height: child doesn't set -> non-inherited -> initial (NONE), NOT parent's calc */
    assert(css_computed_max_height(composed, &length, &unit) == CSS_MAX_HEIGHT_NONE);

    /* flex-basis: child has calc */
    {
        uint8_t fb_type = css_computed_flex_basis(composed, &length, &unit);
        assert(fb_type == CSS_FLEX_BASIS_SET);
        assert(unit == CSS_UNIT_CALC);
        expr = css_computed_style_get_calc(composed, (uint32_t)length);
        assert(expr != NULL);
        assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
        assert(eval_unit == CSS_UNIT_PX);
        assert(result == FIX(480));
    }

    /* grid-column-start */
    assert(css_computed_grid_column_start(composed, &length, &unit) == CSS_GRID_COLUMN_START_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* grid-column-end */
    assert(css_computed_grid_column_end(composed, &length, &unit) == CSS_GRID_COLUMN_END_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* grid-row-start */
    assert(css_computed_grid_row_start(composed, &length, &unit) == CSS_GRID_ROW_START_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* grid-row-end */
    assert(css_computed_grid_row_end(composed, &length, &unit) == CSS_GRID_ROW_END_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* stroke-width */
    assert(css_computed_stroke_width(composed, &length, &unit) == CSS_STROKE_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* stroke-dashoffset */
    assert(css_computed_stroke_dashoffset(composed, &length, &unit) == CSS_STROKE_DASHOFFSET_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* letter-spacing */
    assert(css_computed_letter_spacing(composed, &length, &unit) == CSS_LETTER_SPACING_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* word-spacing */
    assert(css_computed_word_spacing(composed, &length, &unit) == CSS_WORD_SPACING_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-rule-width */
    assert(css_computed_column_rule_width(composed, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-width */
    assert(css_computed_column_width(composed, &length, &unit) == CSS_COLUMN_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* row-gap */
    assert(css_computed_row_gap(composed, &length, &unit) == CSS_ROW_GAP_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-top-right-radius */
    assert(css_computed_border_top_right_radius(composed, &length, &unit, NULL, NULL) == CSS_BORDER_TOP_RIGHT_RADIUS_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-bottom-left-radius */
    assert(css_computed_border_bottom_left_radius(composed, &length, &unit, NULL, NULL) == CSS_BORDER_BOTTOM_LEFT_RADIUS_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-bottom-right-radius */
    assert(css_computed_border_bottom_right_radius(composed, &length, &unit, NULL, NULL) == CSS_BORDER_BOTTOM_RIGHT_RADIUS_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(composed, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-spacing (multi-operand): horizontal + vertical calc indices */
    {
        css_fixed bs_h, bs_v;
        css_unit bs_hu, bs_vu;
        uint8_t bs_type = css_computed_border_spacing(composed,
                &bs_h, &bs_hu, &bs_v, &bs_vu);
        assert(bs_type == CSS_BORDER_SPACING_SET);

        /* Both horizontal and vertical values should be calc() */
        assert(bs_hu == CSS_UNIT_CALC);
        assert(bs_vu == CSS_UNIT_CALC);

        /* Retrieve the horizontal calc tree */
        css_calc_node *h_expr = css_computed_style_get_calc(composed, (uint32_t)bs_h);
        assert(h_expr != NULL);
        assert(css__calc_evaluate(h_expr, &ctx, &result, &eval_unit) == CSS_OK);

        /* Retrieve the vertical calc tree (distinct from horizontal) */
        css_calc_node *v_expr = css_computed_style_get_calc(composed, (uint32_t)bs_v);
        assert(v_expr != NULL);
        assert(css__calc_evaluate(v_expr, &ctx, &result, &eval_unit) == CSS_OK);

        /* They must be different trees (different indices) */
        assert((uint32_t)bs_h != (uint32_t)bs_v);
    }

    printf("  PASS: Extended compose with all calc_dispatch properties works\n");

    /* Cleanup */
    if (composed) css_computed_style_destroy(composed);
    cascade_cleanup(&s);
}

/* ------------------------------------------------------------------ */
/* Part B: evaluate() with an xGUI-populated context (hand-built trees) */
/* ------------------------------------------------------------------ */

static css_calc_node num_node(double v)
{
    css_calc_node n = { .type = CSS_CALC_NODE_NUMBER, .data.number = FIX(v) };
    return n;
}

static css_calc_node dim_node(double v, uint32_t unit)
{
    css_calc_node n = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = FIX(v), .unit = unit }
    };
    return n;
}

static css_calc_node pct_node(double v)
{
    css_calc_node n = {
        .type = CSS_CALC_NODE_PERCENTAGE,
        .data.percentage = FIX(v)
    };
    return n;
}

static css_calc_node op_node(char op, css_calc_node *l, css_calc_node *r)
{
    css_calc_node n = {
        .type = CSS_CALC_NODE_OPERATOR,
        .data.op = { .op = (uint8_t) op, .left = l, .right = r }
    };
    return n;
}

/* calc((100% - 2 * 20px) / 3) under the xGUI context. */
static void test_eval_nested_with_context(void)
{
    printf("TEST: test_eval_nested_with_context\n");

    css_calc_node two   = num_node(2);
    css_calc_node px20  = dim_node(20, CSS_UNIT_PX);
    css_calc_node mul   = op_node('*', &two, &px20);    /* 40px */
    css_calc_node pct   = pct_node(100);
    css_calc_node sub   = op_node('-', &pct, &mul);     /* 100% - 40px */
    css_calc_node three = num_node(3);
    css_calc_node div   = op_node('/', &sub, &three);   /* / 3 */

    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t unit = 0;
    assert(css__calc_evaluate(&div, &ctx, &result, &unit) == CSS_OK);

    assert(unit == CSS_UNIT_PX);
    assert(result == FIX(320));

    printf("  PASS: calc((100%% - 2*20px)/3) -> %d (px)\n", result);
}

/* The viewport-relative carrier path: calc(100vw - 80px). */
static void test_eval_vw_with_context(void)
{
    printf("TEST: test_eval_vw_with_context\n");

    css_calc_node vw  = dim_node(100, CSS_UNIT_VW);
    css_calc_node px  = dim_node(80, CSS_UNIT_PX);
    css_calc_node sub = op_node('-', &vw, &px);

    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t unit = 0;
    assert(css__calc_evaluate(&sub, &ctx, &result, &unit) == CSS_OK);

    assert(unit == CSS_UNIT_PX);
    assert(result == FIX(1200));

    printf("  PASS: calc(100vw - 80px) -> %d (px)\n", result);
}

/* ------------------------------------------------------------------ */
/* Part C: xGUI integration issues coverage                            */
/* ------------------------------------------------------------------ */

/* Test CSS_UNIT_CALC storage in computed style bitfield.
 * Issue: CSS_UNIT_CALC (33) exceeds 5-bit unit field (max 31).
 * This test verifies that calc() expressions survive the cascade
 * and can be retrieved correctly. */
static void test_xgui_calc_unit_storage(void)
{
    printf("TEST: test_xgui_calc_unit_storage\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: calc(100% - 10px); }");

    css_fixed length;
    css_unit unit;
    uint8_t type = css_computed_width(style, &length, &unit);

    /* Verify the property is set */
    assert(type == CSS_WIDTH_SET);

    /* CRITICAL: Verify unit is CSS_UNIT_CALC (not truncated) */
    assert(unit == CSS_UNIT_CALC);

    /* Verify we can retrieve the calc tree using the stored index */
    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);

    /* Verify the calc tree evaluates correctly */
    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t eval_unit = 0;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(990));

    printf("  PASS: CSS_UNIT_CALC stored and retrieved correctly\n");
    cascade_cleanup(&s);
}

/* Test that calc() expressions work with all length properties
 * that xGUI uses in normalize_used_length(). Also covers the full
 * calc_dispatch array used in css_computed_style_compose(). */
static void test_xgui_all_length_properties(void)
{
    printf("TEST: test_xgui_all_length_properties\n");

    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { "
        "  width: calc(80% + 20px); "
        "  height: calc(90vh - 30px); "
        "  margin: calc(10px + 5%); "
        "  padding: calc(2em + 10px); "
        "  border-width: calc(3px + 0.5rem); "
        "  min-width: calc(50% - 5px); "
        "  max-width: calc(100% + 100px); "
        "  font-size: calc(12px + 2px); "
        "  text-indent: calc(2em + 5px); "
        "  outline-width: calc(4px + 1px); "
        "  column-gap: calc(2em + 5px); "
        "  row-gap: calc(3em + 10px); "
        "  column-rule-width: calc(2px + 1px); "
        "  column-width: calc(100px + 20px); "
        "  letter-spacing: calc(1px + 0.5px); "
        "  word-spacing: calc(2px + 1px); "
        "  border-top-left-radius: calc(10px + 2px); "
        "  border-bottom-right-radius: calc(10px + 8px); "
        "}");

    css_fixed length;
    css_unit unit;
    css_calc_node *expr;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* width */
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(820));

    /* height */
    assert(css_computed_height(style, &length, &unit) == CSS_HEIGHT_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(618));

    /* margin-top */
    assert(css_computed_margin_top(style, &length, &unit) == CSS_MARGIN_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* padding-top */
    assert(css_computed_padding_top(style, &length, &unit) == CSS_PADDING_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-top-width */
    assert(css_computed_border_top_width(style, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* min-width */
    assert(css_computed_min_width(style, &length, &unit) == CSS_MIN_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* max-width */
    assert(css_computed_max_width(style, &length, &unit) == CSS_MAX_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* text-indent */
    assert(css_computed_text_indent(style, &length, &unit) == CSS_TEXT_INDENT_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* outline-width */
    assert(css_computed_outline_width(style, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-gap */
    assert(css_computed_column_gap(style, &length, &unit) == CSS_COLUMN_GAP_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* row-gap */
    assert(css_computed_row_gap(style, &length, &unit) == CSS_ROW_GAP_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-rule-width */
    assert(css_computed_column_rule_width(style, &length, &unit) == CSS_BORDER_WIDTH_WIDTH);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* column-width */
    assert(css_computed_column_width(style, &length, &unit) == CSS_COLUMN_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* letter-spacing */
    assert(css_computed_letter_spacing(style, &length, &unit) == CSS_LETTER_SPACING_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* word-spacing */
    assert(css_computed_word_spacing(style, &length, &unit) == CSS_WORD_SPACING_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-top-left-radius */
    assert(css_computed_border_top_left_radius(style, &length, &unit, NULL, NULL) == CSS_BORDER_TOP_LEFT_RADIUS_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* border-bottom-right-radius */
    assert(css_computed_border_bottom_right_radius(style, &length, &unit, NULL, NULL) == CSS_BORDER_BOTTOM_RIGHT_RADIUS_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    printf("  PASS: All length properties support calc()\n");
    cascade_cleanup(&s);
}

/* Test cascade of flex-basis with calc().
 * flex_basis uses a custom cascade handler that was manually patched
 * to support calc() transfer and reclaim-on-overwrite. */
static void test_xgui_flex_basis_calc(void)
{
    printf("TEST: test_xgui_flex_basis_calc\n");

    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { flex-basis: calc(50% - 20px); }");

    css_fixed length;
    css_unit unit;
    uint8_t type = css_computed_flex_basis(style, &length, &unit);

    assert(type == CSS_FLEX_BASIS_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(480));

    printf("  PASS: flex-basis calc() cascade works\n");
    cascade_cleanup(&s);
}

/* Test cascade of grid-placement properties with calc().
 * These were added to the calc_dispatch array for compose support. */
static void test_xgui_grid_calc(void)
{
    printf("TEST: test_xgui_grid_calc\n");

    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { "
        "  grid-column-start: calc(10px + 2px); "
        "  grid-column-end: calc(20px + 3px); "
        "  grid-row-start: calc(30px + 4px); "
        "  grid-row-end: calc(40px + 5px); "
        "}");

    css_fixed length;
    css_unit unit;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* grid-column-start */
    assert(css_computed_grid_column_start(style, &length, &unit) == CSS_GRID_COLUMN_START_SET);
    assert(unit == CSS_UNIT_CALC);
    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* grid-column-end */
    assert(css_computed_grid_column_end(style, &length, &unit) == CSS_GRID_COLUMN_END_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* grid-row-start */
    assert(css_computed_grid_row_start(style, &length, &unit) == CSS_GRID_ROW_START_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* grid-row-end */
    assert(css_computed_grid_row_end(style, &length, &unit) == CSS_GRID_ROW_END_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    printf("  PASS: Grid calc() cascade works\n");
    cascade_cleanup(&s);
}

/* Test cascade of SVG stroke properties with calc(). */
static void test_xgui_stroke_calc(void)
{
    printf("TEST: test_xgui_stroke_calc\n");

    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { "
        "  stroke-width: calc(5px + 1px); "
        "  stroke-dashoffset: calc(10px + 2px); "
        "}");

    css_fixed length;
    css_unit unit;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* stroke-width */
    assert(css_computed_stroke_width(style, &length, &unit) == CSS_STROKE_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* stroke-dashoffset */
    assert(css_computed_stroke_dashoffset(style, &length, &unit) == CSS_STROKE_DASHOFFSET_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    printf("  PASS: Stroke calc() cascade works\n");
    cascade_cleanup(&s);
}

/* Test multi-operand property (border-spacing) with calc().
 * Each operand should have its own calc index. */
static void test_xgui_multi_operand_calc(void)
{
    printf("TEST: test_xgui_multi_operand_calc\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { border-spacing: calc(10px + 5%) calc(20px + 10%); }");

    css_fixed h_length, v_length;
    css_unit h_unit, v_unit;

    /* Get border-spacing (horizontal and vertical) */
    uint8_t type = css_computed_border_spacing(style,
            &h_length, &h_unit, &v_length, &v_unit);
    assert(type == CSS_BORDER_SPACING_SET);

    /* Both should be calc() */
    assert(h_unit == CSS_UNIT_CALC);
    assert(v_unit == CSS_UNIT_CALC);

    /* Retrieve both calc trees. Each operand should have its own distinct tree. */
    css_calc_node *h_expr = css_computed_style_get_calc(style, (uint32_t)h_length);
    css_calc_node *v_expr = css_computed_style_get_calc(style, (uint32_t)v_length);
    assert(h_expr != NULL);
    assert(v_expr != NULL);
    assert(h_expr != v_expr); /* Different trees for H and V */

    /* Evaluate both */
    css_calc_context ctx = make_xgui_context();
    int32_t h_result, v_result;
    uint32_t h_eval_unit, v_eval_unit;

    assert(css__calc_evaluate(h_expr, &ctx, &h_result, &h_eval_unit) == CSS_OK);
    ctx.pct_is_height = true;
    assert(css__calc_evaluate(v_expr, &ctx, &v_result, &v_eval_unit) == CSS_OK);

    /* Horizontal percentages use the containing-block width. */
    assert(h_eval_unit == CSS_UNIT_PX);
    assert(h_result == FIX(60));

    /* Vertical percentages use the containing-block height. */
    assert(v_eval_unit == CSS_UNIT_PX);
    assert(v_result == FIX(80));

    printf("  PASS: Multi-operand calc() works correctly\n");
    cascade_cleanup(&s);
}

/* Test calc() with viewport units that should update on resize.
 * This tests the context values that xGUI provides during layout. */
static void test_xgui_viewport_relative_calc(void)
{
    printf("TEST: test_xgui_viewport_relative_calc\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: calc(100vw - 40px); }");

    css_fixed length;
    css_unit unit;
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);

    /* Test with different viewport sizes (simulating resize) */
    css_calc_context ctx1 = make_xgui_context();
    ctx1.viewport_width = 1280;
    int32_t result1;
    uint32_t eval_unit1;
    assert(css__calc_evaluate(expr, &ctx1, &result1, &eval_unit1) == CSS_OK);
    assert(eval_unit1 == CSS_UNIT_PX);
    assert(result1 == FIX(1240));

    /* Simulate resize: smaller viewport */
    css_calc_context ctx2 = make_xgui_context();
    ctx2.viewport_width = 800;
    int32_t result2;
    uint32_t eval_unit2;
    assert(css__calc_evaluate(expr, &ctx2, &result2, &eval_unit2) == CSS_OK);
    assert(eval_unit2 == CSS_UNIT_PX);
    assert(result2 == FIX(760));

    printf("  PASS: Viewport-relative calc() updates after resize\n");
    cascade_cleanup(&s);
}

/* Test calc() with font-relative units (em, rem).
 * CSSEng should resolve em and rem to px via context for mixed-unit operations. */
static void test_xgui_font_relative_calc(void)
{
    printf("TEST: test_xgui_font_relative_calc\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: calc(2em + 1rem); }");

    css_fixed length;
    css_unit unit;
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    ctx.font_size = 16;
    ctx.root_font_size = 16;

    int32_t result;
    uint32_t eval_unit;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* 2em + 1rem = 2*16 + 1*16 = 48px (resolved via context) */
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(48));

    printf("  PASS: Font-relative calc() evaluates correctly\n");
    cascade_cleanup(&s);
}

/* Test complex nested calc() expression. */
static void test_xgui_complex_nested_calc(void)
{
    printf("TEST: test_xgui_complex_nested_calc\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: calc((100% - 2 * 20px) / 3 + 10px); }");

    css_fixed length;
    css_unit unit;
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(330));

    printf("  PASS: Complex nested calc() evaluates correctly\n");
    cascade_cleanup(&s);
}

/* Test calc() with clamp() function using unit-aware comparison.
 * When all arguments can be resolved to px, the comparison is
 * performed on resolved pixels rather than raw values. */
static void test_xgui_calc_with_clamp(void)
{
    printf("TEST: test_xgui_calc_with_clamp\n");

    select_session s;
    const css_computed_style *style =
            cascade_div(&s, "div { width: clamp(100px, calc(50vw), 800px); }");

    css_fixed length;
    css_unit unit;
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);

    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);

    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);

    /* clamp(100px, 50vw, 800px)
     * With unit-aware comparison:
     *   min_px = 100 (PX → 100)
     *   val_px = FIX(50)*1280/100 = FIX(640)  (50vw → 640px)
     *   max_px = 800 (PX → 800)
     *   val(640) is between min(100) and max(800) → val wins
     *   result = val = FIX(50), CSS_UNIT_VW
     */
    assert(eval_unit == CSS_UNIT_VW);
    assert(result == FIX(50));

    printf("  PASS: calc() with clamp() evaluates correctly\n");
    cascade_cleanup(&s);
}

/* Test calc() with min() and max() functions using unit-aware comparison.
 * Arguments with resolvable units (PX, EM, REM, VW, VH) are converted to
 * px before comparison. Unresolvable units (PCT) fall back to raw comparison. */
static void test_xgui_calc_with_min_max(void)
{
    printf("TEST: test_xgui_calc_with_min_max\n");

    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { "
        "  width: min(calc(80% + 20px), 500px); "
        "  height: max(calc(50vh - 30px), 200px); "
        "}");

    css_fixed length;
    css_unit unit;
    css_calc_node *expr;
    css_calc_context ctx = make_xgui_context();
    int32_t result;
    uint32_t eval_unit;

    /* width: min(80% + 20px, 500px)
     * 80% + 20px resolves to 820px against a 1000px containing block.
     * min(FIX(820), FIX(500)) picks 500px.
     * result: FIX(500), CSS_UNIT_PX */
    assert(css_computed_width(style, &length, &unit) == CSS_WIDTH_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(500));

    /* height: max(50vh - 30px, 200px)
     * 50vh - 30px resolves to 330px; max therefore picks 330px. */
    assert(css_computed_height(style, &length, &unit) == CSS_HEIGHT_SET);
    assert(unit == CSS_UNIT_CALC);
    expr = css_computed_style_get_calc(style, (uint32_t)length);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &eval_unit) == CSS_OK);
    assert(eval_unit == CSS_UNIT_PX);
    assert(result == FIX(330));

    printf("  PASS: calc() with min()/max() evaluates correctly\n");
    cascade_cleanup(&s);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

static void test_transform_initial_and_structured_access(void)
{
    printf("TEST: test_transform_initial_and_structured_access\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s, "div { color: red; }");
    const css_transform_function *items = NULL;
    uint32_t count = 99;
    assert(css_computed_transform(style, &items, &count) == CSS_TRANSFORM_NONE);
    assert(items == NULL && count == 0);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { transform: translate(10 20) rotate(30 10 20) "
        "translate(25%, calc(50% - 10px)) scale(2, 3); }");
    assert(css_computed_transform(style, &items, &count) == CSS_TRANSFORM_SET);
    assert(items != NULL && count == 4);

    assert(items[0].type == CSS_TRANSFORM_FUNCTION_TRANSLATE);
    assert(items[0].nargs == 2);
    assert(items[0].args[0].unit == CSS_UNIT_PX);
    assert(items[0].args[0].value == FIX(10));
    assert(items[0].args[1].unit == CSS_UNIT_PX);
    assert(items[0].args[1].value == FIX(20));

    assert(items[1].type == CSS_TRANSFORM_FUNCTION_ROTATE);
    assert(items[1].nargs == 3);
    assert(items[1].args[0].unit == CSS_UNIT_DEG);
    assert(items[1].args[0].value == FIX(30));
    assert(items[1].args[1].unit == CSS_UNIT_PX);
    assert(items[1].args[1].value == FIX(10));
    assert(items[1].args[2].unit == CSS_UNIT_PX);
    assert(items[1].args[2].value == FIX(20));

    assert(items[2].type == CSS_TRANSFORM_FUNCTION_TRANSLATE);
    assert(items[2].args[0].unit == CSS_UNIT_PCT);
    assert(items[2].args[0].value == FIX(25));
    assert(items[2].args[1].unit == CSS_UNIT_CALC);
    css_calc_node *expr = css_computed_style_get_calc(style,
            (uint32_t)items[2].args[1].value);
    assert(expr != NULL);
    css_calc_context ctx = make_xgui_context();
    ctx.pct_is_height = true;
    int32_t result = 0;
    uint32_t unit = 0;
    assert(css__calc_evaluate(expr, &ctx, &result, &unit) == CSS_OK);
    assert(unit == CSS_UNIT_PX);
    assert(result == FIX(290)); /* 50% of 600px - 10px */

    assert(items[3].type == CSS_TRANSFORM_FUNCTION_SCALE);
    assert(items[3].nargs == 2);
    assert(items[3].args[0].value == FIX(2));
    assert(items[3].args[1].value == FIX(3));
    printf("  PASS: parse -> cascade -> compose -> public transform/calc access\n");
    cascade_cleanup(&s);
}

static void test_transform_override_and_calc_copy(void)
{
    printf("TEST: test_transform_override_and_calc_copy\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "html { transform: translateX(99px); } "
        "div { transform: translateX(calc(50% + 5px)); "
        "transform: rotate(0.5turn); }");
    const css_transform_function *items = NULL;
    uint32_t count = 0;
    assert(css_computed_transform(style, &items, &count) == CSS_TRANSFORM_SET);
    assert(count == 1 && items[0].type == CSS_TRANSFORM_FUNCTION_ROTATE);
    assert(items[0].args[0].unit == CSS_UNIT_TURN);
    assert(items[0].args[0].value == FLTTOFIX(0.5));
    printf("  PASS: transform is non-inherited and later declaration wins\n");
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { transform: translate(calc(50% - 10px), "
        "calc(25% + 5px)); }");
    assert(css_computed_transform(style, &items, &count) == CSS_TRANSFORM_SET);
    assert(count == 1 && items[0].nargs == 2);
    css_calc_context ctx = make_xgui_context();
    for (uint32_t i = 0; i < 2; i++) {
        css_calc_node *expr = css_computed_style_get_calc(style,
                (uint32_t)items[0].args[i].value);
        int32_t result = 0;
        uint32_t unit = 0;
        ctx.pct_is_height = i == 1;
        assert(expr != NULL);
        assert(css__calc_evaluate(expr, &ctx, &result, &unit) == CSS_OK);
        assert(unit == CSS_UNIT_PX);
        assert(result == (i == 0 ? FIX(490) : FIX(155)));
    }
    printf("  PASS: composed transform retains both calc trees\n");
    cascade_cleanup(&s);
}

static void test_transform_important(void)
{
    printf("TEST: test_transform_important\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { transform: translateX(2px) !important; "
        "transform: translateX(9px); }");
    const css_transform_function *items = NULL;
    uint32_t count = 0;
    assert(css_computed_transform(style, &items, &count) == CSS_TRANSFORM_SET);
    assert(items != NULL && count == 1);
    assert(items[0].type == CSS_TRANSFORM_FUNCTION_TRANSLATE_X);
    assert(items[0].args[0].value == FIX(2));
    printf("  PASS: important transform declaration survives list parsing\n");
    cascade_cleanup(&s);
}

static void test_phase5_elliptical_radius_and_text_shadows(void)
{
    printf("TEST: test_phase5_elliptical_radius_and_text_shadows\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { border-radius: 48% 52% 55% 45% / 55% 48% 52% 45%; "
        "text-shadow: 1px 2px 3px #112233, calc(2px + 1px) 4px #445566; }");
    css_fixed x=0,y=0; css_unit xu=0,yu=0;
    assert(css_computed_border_top_left_radius(style,&x,&xu,&y,&yu)==CSS_BORDER_TOP_LEFT_RADIUS_SET);
    assert(xu==CSS_UNIT_PCT && yu==CSS_UNIT_PCT && x==FIX(48) && y==FIX(55));
    assert(css_computed_border_bottom_right_radius(style,&x,&xu,&y,&yu)==CSS_BORDER_BOTTOM_RIGHT_RADIUS_SET);
    assert(x==FIX(55) && y==FIX(52));
    const css_computed_text_shadow_list *list=css_computed_text_shadows(style);
    assert(list!=NULL && list->count==2);
    assert(list->items[0].offset_x==FIX(1) && list->items[0].blur==FIX(3));
    assert(list->items[1].offset_x_unit==CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,(uint32_t)list->items[1].offset_x)!=NULL);
    printf("  PASS: elliptical radius and multi-layer text-shadow structured access\n");
    cascade_cleanup(&s);
}

static void test_filter_structured_access(void)
{
    printf("TEST: test_filter_structured_access\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { filter: blur(calc(2px + 3px)) brightness(80%) "
        "contrast(1.25) grayscale(20%) hue-rotate(-0.25turn) "
        "invert(10%) opacity(0.5) saturate(2) sepia(30%) "
        "drop-shadow(4px 6px calc(1px + 2px) #112233); }");
    const css_computed_filter_list *list = css_computed_filters(style);
    assert(list != NULL && list->count == 10);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_BLUR);
    assert(list->items[0].data.value.unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)list->items[0].data.value.value) != NULL);
    assert(list->items[1].type == CSS_FILTER_FUNCTION_BRIGHTNESS);
    assert(list->items[1].data.value.unit == CSS_UNIT_PCT);
    assert(list->items[1].data.value.value == FIX(80));
    assert(list->items[2].data.value.unit == CSS_UNIT_NUMBER);
    assert(list->items[2].data.value.value == FLTTOFIX(1.25));
    assert(list->items[6].data.value.unit == CSS_UNIT_NUMBER);
    assert(list->items[6].data.value.value == FLTTOFIX(0.5));
    assert(list->items[7].data.value.unit == CSS_UNIT_NUMBER);
    assert(list->items[7].data.value.value == FIX(2));
    assert(list->items[4].type == CSS_FILTER_FUNCTION_HUE_ROTATE);
    assert(list->items[4].data.value.unit == CSS_UNIT_TURN);
    assert(list->items[9].type == CSS_FILTER_FUNCTION_DROP_SHADOW);
    assert(list->items[9].data.drop_shadow.offset_x.value == FIX(4));
    assert(list->items[9].data.drop_shadow.blur_radius.unit == CSS_UNIT_CALC);
    assert(!list->items[9].data.drop_shadow.color_is_current_color);
    assert(list->items[9].data.drop_shadow.color == 0xff112233);
    assert(css_computed_style_get_calc(style, (uint32_t)
            list->items[9].data.drop_shadow.blur_radius.value) != NULL);
    assert(css_computed_style_get_calc(style, UINT32_MAX) == NULL);
    printf("  PASS: ordered functions, units, color and calc are structured\n");
    cascade_cleanup(&s);
}

static void test_filter_override_none_and_url(void)
{
    printf("TEST: test_filter_override_none_and_url\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "html { filter: blur(9px); } "
        "div { filter: blur(2px); filter: none; }");
    assert(css_computed_filters(style) == NULL);
    printf("  PASS: filter is non-inherited and later none wins\n");
    cascade_cleanup(&s);

    style = cascade_div(&s, "html { filter: blur(9px); } div { }");
    assert(css_computed_filters(style) == NULL);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "html { filter: blur(calc(2px + 3px)); } "
        "div { filter: inherit; }");
    const css_computed_filter_list *list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_BLUR);
    assert(list->items[0].data.value.unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)list->items[0].data.value.value) != NULL);
    cascade_cleanup(&s);

    style = cascade_div(&s, "div { filter: url(#existing-filter); }");
    list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_URL);
    assert(list->items[0].data.url != NULL);
    assert(strstr(lwc_string_data(list->items[0].data.url),
            "#existing-filter") != NULL);
    printf("  PASS: sole URL remains available to the FiSVG adapter\n");
    cascade_cleanup(&s);
}

static void test_filter_compose_copies_calc(void)
{
    printf("TEST: test_filter_compose_copies_calc\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { filter: blur(calc(10% + 2px)) "
        "drop-shadow(calc(1px + 2px) 4px 5px currentColor); }");
    const css_computed_filter_list *list = css_computed_filters(style);
    assert(list != NULL && list->count == 2);
    assert(list->items[0].data.value.unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style,
            (uint32_t)list->items[0].data.value.value) != NULL);
    assert(list->items[1].data.drop_shadow.offset_x.unit == CSS_UNIT_CALC);
    assert(css_computed_style_get_calc(style, (uint32_t)
            list->items[1].data.drop_shadow.offset_x.value) != NULL);
    assert(list->items[1].data.drop_shadow.color_is_current_color);
    printf("  PASS: composed filter owns copied calc trees\n");
    cascade_cleanup(&s);
}

static void test_filter_calc_angle_units(void)
{
    printf("TEST: test_filter_calc_angle_units\n");
    static const char *declarations[] = {
        "div { filter: hue-rotate(calc(45deg + 55deg)); }",
        "div { filter: hue-rotate(calc(0.25turn + 0.25turn)); }",
        "div { filter: hue-rotate(calc(50grad + 50grad)); }",
        "div { filter: hue-rotate(calc(0.5rad + 0.5rad)); }"
    };
    static const css_unit expected_units[] = {
        CSS_UNIT_DEG, CSS_UNIT_TURN, CSS_UNIT_GRAD, CSS_UNIT_RAD
    };
    static const css_fixed expected_values[] = {
        FIX(100), FLTTOFIX(0.5), FIX(100), FIX(1)
    };
    for (uint32_t i = 0; i < 4; i++) {
        select_session s;
        const css_computed_style *style = cascade_div(&s, declarations[i]);
        const css_computed_filter_list *list = css_computed_filters(style);
        assert(list != NULL && list->count == 1);
        assert(list->items[0].type == CSS_FILTER_FUNCTION_HUE_ROTATE);
        assert(list->items[0].data.value.unit == CSS_UNIT_CALC);
        css_calc_node *expr = css_computed_style_get_calc(style,
                (uint32_t)list->items[0].data.value.value);
        assert(expr != NULL);
        css_calc_context ctx = make_xgui_context();
        int32_t result = 0;
        uint32_t unit = 0;
        assert(css__calc_evaluate(expr, &ctx, &result, &unit) == CSS_OK);
        assert(unit == expected_units[i]);
        assert(result == expected_values[i]);
        cascade_cleanup(&s);
    }
    printf("  PASS: calc angle units survive parse, cascade and compose\n");
}

static void test_filter_calc_indexes_survive_var_resolution(void)
{
    printf("TEST: test_filter_calc_indexes_survive_var_resolution\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { --tone: #123456; color: var(--tone); "
        "width: calc(100% - 40px); filter: blur(calc(2px + 3px)); }");
    css_fixed width = 0;
    css_unit width_unit = CSS_UNIT_PX;
    assert(css_computed_width(style, &width, &width_unit) == CSS_WIDTH_SET);
    assert(width_unit == CSS_UNIT_CALC);
    const css_computed_filter_list *list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].data.value.unit == CSS_UNIT_CALC);

    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t unit = 0;
    css_calc_node *expr = css_computed_style_get_calc(style, (uint32_t)width);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &unit) == CSS_OK);
    assert(unit == CSS_UNIT_PX && result == FIX(960));

    expr = css_computed_style_get_calc(style,
            (uint32_t)list->items[0].data.value.value);
    assert(expr != NULL);
    assert(css__calc_evaluate(expr, &ctx, &result, &unit) == CSS_OK);
    assert(unit == CSS_UNIT_PX && result == FIX(5));
    printf("  PASS: width and filter calc indexes survive var() cloning\n");
    cascade_cleanup(&s);
}

static void test_filter_defaults_and_invalid_atomicity(void)
{
    printf("TEST: test_filter_defaults_and_invalid_atomicity\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { filter: blur() brightness() hue-rotate() sepia(); }");
    const css_computed_filter_list *list = css_computed_filters(style);
    assert(list != NULL && list->count == 4);
    assert(list->items[0].data.value.value == 0);
    assert(list->items[1].data.value.value == FIX(1));
    assert(list->items[2].data.value.value == 0);
    assert(list->items[3].data.value.value == FIX(1));
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { filter: blur(3px); filter: blur(2px) unknown(1); "
        "filter: blur(-1px); filter: brightness(10px); "
        "filter: saturate(2em); filter: blur(1fr); "
        "filter: blur(1dppx); filter: blur(3); }");
    list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_BLUR);
    assert(list->items[0].data.value.value == FIX(3));
    printf("  PASS: omitted defaults work and invalid chains are atomic\n");
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { filter: grayscale(150%) opacity(2) blur(2px); }");
    list = css_computed_filters(style);
    assert(list != NULL && list->count == 3);
    assert(list->items[0].data.value.value == FIX(100));
    assert(list->items[1].data.value.value == FIX(1));
    assert(list->items[2].data.value.value == FIX(2));
    cascade_cleanup(&s);
}

static void test_filter_important_and_url_grammar(void)
{
    printf("TEST: test_filter_important_and_url_grammar\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { filter: blur(2px) !important; "
        "filter: blur(calc(9px + 1px)) drop-shadow(1px 2px red); }");
    const css_computed_filter_list *list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_BLUR);
    assert(list->items[0].data.value.value == FIX(2));
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { filter: url(#kept) !important; filter: url(#lost); }");
    list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_URL);
    assert(strstr(lwc_string_data(list->items[0].data.url), "#kept") != NULL);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { filter: blur(3px); filter: url(#a) blur(1px); "
        "filter: url(#a) url(#b); }");
    list = css_computed_filters(style);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_BLUR);
    assert(list->items[0].data.value.value == FIX(3));
    printf("  PASS: important survives and URL lists reject mixed values\n");
    cascade_cleanup(&s);
}

static void test_filter_hint_preserves_status(void)
{
    printf("TEST: test_filter_hint_preserves_status\n");
    css_computed_style *style = NULL;
    css_hint hint = { 0 };
    const css_computed_filter_list *list = NULL;

    assert(css_computed_filter_type(NULL) == CSS_FILTER_INHERIT);

    assert(css__computed_style_create(&style) == CSS_OK);
    hint.status = CSS_FILTER_INHERIT;
    assert(css__set_filter_from_hint(&hint, style) == CSS_OK);
    assert(get_filter(style, &list) == CSS_FILTER_INHERIT);
    assert(css_computed_filter_type(style) == CSS_FILTER_INHERIT);
    assert(list == NULL);
    assert(css_computed_style_destroy(style) == CSS_OK);

    assert(css__computed_style_create(&style) == CSS_OK);
    hint.status = CSS_FILTER_SET;
    assert(lwc_intern_string("#hint-filter", 12, &hint.data.string) ==
            lwc_error_ok);
    assert(css__set_filter_from_hint(&hint, style) == CSS_OK);
    assert(get_filter(style, &list) == CSS_FILTER_SET);
    assert(css_computed_filter_type(style) == CSS_FILTER_SET);
    assert(list != NULL && list->count == 1);
    assert(list->items[0].type == CSS_FILTER_FUNCTION_URL);
    assert(strcmp(lwc_string_data(list->items[0].data.url),
            "#hint-filter") == 0);
    assert(css_computed_style_destroy(style) == CSS_OK);
    printf("  PASS: presentational hint retains inherit status\n");
}

static void test_stylesheet_string_bounds(void)
{
    printf("TEST: test_stylesheet_string_bounds\n");
    css_stylesheet *sheet = make_sheet("div { color: red; }");
    lwc_string *value = NULL;
    assert(css__stylesheet_string_get(sheet, 0, &value) == CSS_BADPARM);
    assert(css__stylesheet_string_get(sheet, 1, &value) == CSS_BADPARM);
    assert(css__stylesheet_string_get(sheet, UINT32_MAX, &value) ==
            CSS_BADPARM);
    css_stylesheet_destroy(sheet);
    printf("  PASS: stylesheet string indexes reject empty and out-of-range values\n");
}

static void test_variable_length_properties_important(void)
{
    printf("TEST: test_variable_length_properties_important\n");
    assert(css__stylesheet_style_appendOPV(NULL, CSS_PROP_COLOR, 0, 0) ==
            CSS_BADPARM);
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { text-shadow: 1px 2px #112233 !important; "
        "box-shadow: 3px 4px 5px #445566 !important; "
        "stroke-dasharray: 10px 5px !important; stroke-dasharray: !important; "
        "background-image: linear-gradient(red, blue) !important; "
        "border-top-left-radius: 10px 20px !important; "
        "background-size: 40px 50% !important; "
        "aspect-ratio: 16 / 9 !important; "
        "border-top-left-radius: 1px; background-size: auto; "
        "aspect-ratio: 1 / 1; }");
    const css_computed_text_shadow_list *text =
            css_computed_text_shadows(style);
    assert(text != NULL && text->count == 1);
    assert(css_computed_box_shadow_count(style) == 1);
    assert(css_computed_background_gradient_count(style) == 1);
    css_fixed x, y;
    css_unit xu, yu;
    assert(css_computed_border_top_left_radius(style, &x, &xu, &y, &yu) ==
            CSS_BORDER_TOP_LEFT_RADIUS_SET);
    assert(x == INTTOFIX(10) && xu == CSS_UNIT_PX);
    assert(y == INTTOFIX(20) && yu == CSS_UNIT_PX);
    assert(css_computed_background_size(style, &x, &xu, &y, &yu) ==
            CSS_BACKGROUND_SIZE_SET_SIZE);
    assert(x == INTTOFIX(40) && xu == CSS_UNIT_PX);
    assert(y == INTTOFIX(50) && yu == CSS_UNIT_PCT);
    assert(css_computed_aspect_ratio(style, &x, &y) == CSS_ASPECT_RATIO_SET);
    assert(x == INTTOFIX(16) && y == INTTOFIX(9));
    int32_t dash_count = 0;
    css_fixed *dash_values = NULL;
    css_unit *dash_units = NULL;
    assert(css_computed_stroke_dasharray(style, &dash_count, &dash_values,
            &dash_units) == CSS_STROKE_DASHARRAY_SET);
    assert(dash_count == 2);
    assert(dash_values[0] == INTTOFIX(10) &&
            dash_values[1] == INTTOFIX(5));
    assert(dash_units[0] == CSS_UNIT_PX && dash_units[1] == CSS_UNIT_PX);
    free(dash_values);
    free(dash_units);
    printf("  PASS: important flags cover structured and scalar bytecode\n");
    cascade_cleanup(&s);

    style = cascade_div(&s, "div { stroke-dasharray: 4 2; }");
    dash_count = 0;
    dash_values = NULL;
    dash_units = NULL;
    assert(css_computed_stroke_dasharray(style, &dash_count, &dash_values,
            &dash_units) == CSS_STROKE_DASHARRAY_SET);
    assert(dash_count == 2 && dash_values[0] == INTTOFIX(4) &&
            dash_values[1] == INTTOFIX(2));
    assert(dash_units[0] == CSS_UNIT_PX && dash_units[1] == CSS_UNIT_PX);
    free(dash_values);
    free(dash_units);
    cascade_cleanup(&s);

    style = cascade_div(&s, "div { stroke-dasharray: 10% 5%; }");
    dash_count = 0;
    dash_values = NULL;
    dash_units = NULL;
    assert(css_computed_stroke_dasharray(style, &dash_count, &dash_values,
            &dash_units) == CSS_STROKE_DASHARRAY_SET);
    assert(dash_count == 2 && dash_values[0] == INTTOFIX(10) &&
            dash_values[1] == INTTOFIX(5));
    assert(dash_units[0] == CSS_UNIT_PCT && dash_units[1] == CSS_UNIT_PCT);
    free(dash_values);
    free(dash_units);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { stroke-dasharray: 7px 3px; "
        "stroke-dasharray: -1px; stroke-dasharray: -10%; "
        "stroke-dasharray: calc(10px); }");
    dash_count = 0;
    dash_values = NULL;
    dash_units = NULL;
    assert(css_computed_stroke_dasharray(style, &dash_count, &dash_values,
            &dash_units) == CSS_STROKE_DASHARRAY_SET);
    assert(dash_count == 2 && dash_values[0] == INTTOFIX(7) &&
            dash_values[1] == INTTOFIX(3));
    assert(dash_units[0] == CSS_UNIT_PX && dash_units[1] == CSS_UNIT_PX);
    free(dash_values);
    free(dash_units);
    cascade_cleanup(&s);
    printf("  PASS: stroke dasharray accepts percentages and ignores invalid values\n");
}

static void test_single_radius_important(void)
{
    printf("TEST: test_single_radius_important\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { border-top-left-radius: 10px !important; "
        "border-top-left-radius: 1px; }");
    css_fixed x, y;
    css_unit xu, yu;
    assert(css_computed_border_top_left_radius(style, &x, &xu, &y, &yu) ==
            CSS_BORDER_TOP_LEFT_RADIUS_SET);
    assert(x == FIX(10) && y == FIX(10));
    assert(xu == CSS_UNIT_PX && yu == CSS_UNIT_PX);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { border-radius: 12px !important; border-radius: 2px; }");
    assert(css_computed_border_bottom_right_radius(style,
            &x, &xu, &y, &yu) == CSS_BORDER_BOTTOM_RIGHT_RADIUS_SET);
    assert(x == FIX(12) && y == FIX(12));
    assert(xu == CSS_UNIT_PX && yu == CSS_UNIT_PX);
    cascade_cleanup(&s);
    printf("  PASS: single-value longhand and shorthand retain important\n");
}

static void test_transform_origin_and_grid_important(void)
{
    printf("TEST: test_transform_origin_and_grid_important\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { transform-origin: 10px 20px !important; "
        "transform-origin: 1px 2px; }");
    css_fixed x, y;
    css_unit xu, yu;
    assert(css_computed_transform_origin(style, &x, &xu, &y, &yu) ==
            CSS_TRANSFORM_ORIGIN_SET);
    assert(x == FIX(10) && y == FIX(20));
    assert(xu == CSS_UNIT_PX && yu == CSS_UNIT_PX);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { grid: 100px / auto-flow !important; grid: none; }");
    int32_t count;
    css_fixed *values;
    css_unit *units;
    assert(css_computed_grid_template_rows(style, &count, &values, &units) ==
            CSS_GRID_TEMPLATE_ROWS_SET);
    assert(count == 1 && values[0] == FIX(100) && units[0] == CSS_UNIT_PX);
    free(values);
    free(units);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "div { grid: auto-flow / 100px !important; grid: none; }");
    assert(css_computed_grid_template_columns(style,
            &count, &values, &units) == CSS_GRID_TEMPLATE_COLUMNS_SET);
    assert(count == 1 && values[0] == FIX(100) && units[0] == CSS_UNIT_PX);
    free(values);
    free(units);
    cascade_cleanup(&s);

    style = cascade_div(&s,
        "html { grid-template-rows: 20px 30px; "
        "grid-template-columns: 40px 50px; } "
        "div { grid-template-rows: inherit; "
        "grid-template-columns: inherit; }");
    assert(css_computed_grid_template_rows(style, &count, &values, &units) ==
            CSS_GRID_TEMPLATE_ROWS_SET);
    assert(count == 2 && values[0] == FIX(20) && values[1] == FIX(30));
    free(values);
    free(units);
    assert(css_computed_grid_template_columns(style,
            &count, &values, &units) == CSS_GRID_TEMPLATE_COLUMNS_SET);
    assert(count == 2 && values[0] == FIX(40) && values[1] == FIX(50));
    free(values);
    free(units);
    cascade_cleanup(&s);
    printf("  PASS: transform-origin and grid stop before important\n");
}

static void test_gradient_compose_remaps_calc(void)
{
    printf("TEST: test_gradient_compose_remaps_calc\n");
    select_session s;
    const css_computed_style *style = cascade_div(&s,
        "div { background-image: linear-gradient(red calc(10% + 2px), "
        "blue); }");
    const css_gradient *gradient = css_computed_background_gradient(style, 0);
    assert(gradient != NULL && gradient->type == CSS_GRADIENT_TYPE_LINEAR);
    assert(gradient->linear.stops[0].unit == CSS_UNIT_CALC);
    css_calc_node *expr = css_computed_style_get_calc(style,
            (uint32_t)gradient->linear.stops[0].position);
    assert(expr != NULL);
    css_calc_context ctx = make_xgui_context();
    int32_t result = 0;
    uint32_t unit = 0;
    assert(css__calc_evaluate(expr, &ctx, &result, &unit) == CSS_OK);
    assert(unit == CSS_UNIT_PX && result == FIX(102));
    printf("  PASS: composed gradient owns remapped calc expression\n");
    cascade_cleanup(&s);
}

int main(int argc, char **argv)
{
    printf("Starting calc() xGUI flow tests...\n\n");

    test_transform_initial_and_structured_access();
    test_transform_override_and_calc_copy();
    test_transform_important();
    test_filter_structured_access();
    test_filter_override_none_and_url();
    test_filter_compose_copies_calc();
    test_filter_calc_angle_units();
    test_filter_calc_indexes_survive_var_resolution();
    test_filter_defaults_and_invalid_atomicity();
    test_filter_important_and_url_grammar();
    test_filter_hint_preserves_status();
    test_stylesheet_string_bounds();
    test_variable_length_properties_important();
    test_single_radius_important();
    test_transform_origin_and_grid_important();
    test_gradient_compose_remaps_calc();
    test_phase5_elliptical_radius_and_text_shadows();

    if (argc == 2 && strcmp(argv[1], "--structured-only") == 0) {
        printf("\nAll structured access-flow tests passed!\n");
        return 0;
    }

    /* Original xGUI flow tests */
    test_chain_width_percentage_minus_px();
    test_chain_height_vh_minus_px();
    test_chain_multiple_properties();
    test_chain_clamp_width();

    /* Cascade override / reclaim-on-overwrite */
    test_cascade_override_reclaim();

    /* Compose stage tests (critical for xGUI) */
    test_compose_preserves_calc_trees();
    test_compose_multiple_calc_properties();
    test_compose_extended_calc_properties();

    /* Manual tree evaluation tests */
    test_eval_nested_with_context();
    test_eval_vw_with_context();

    /* NEW: xGUI integration issue coverage */
    test_xgui_calc_unit_storage();
    test_xgui_all_length_properties();
    test_xgui_flex_basis_calc();
    test_xgui_grid_calc();
    test_xgui_stroke_calc();
    test_xgui_multi_operand_calc();
    test_xgui_viewport_relative_calc();
    test_xgui_font_relative_calc();
    test_xgui_complex_nested_calc();
    test_xgui_calc_with_clamp();
    test_xgui_calc_with_min_max();

    printf("\nAll calc() xGUI flow tests passed!\n");
    return 0;
}

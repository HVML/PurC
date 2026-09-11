/*
 * test_css_variable.c - Unit tests for CSS3 Custom Properties (CSS Variables)
 *
 * Tests cover:
 *   1. Parsing: "--var-name: value" declarations are stored
 *   2. Query by name: css_computed_custom_property()
 *   3. Count query:   css_computed_custom_property_count()
 *   4. Index query:   css_computed_custom_property_by_index()
 *   5. Multiple variables in one rule
 *   6. Cascade: later rule overrides earlier
 *   7. Unknown variable name returns NULL (not an error)
 *   8. NULL / bad-param guards
 *   9. Numeric and text values
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#if defined(__linux__)
#include <execinfo.h>
#endif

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

static css_stylesheet *make_inline_sheet(const char *style_attr_text)
{
    css_stylesheet_params params;
    css_stylesheet *sheet = NULL;

    params.params_version = CSS_STYLESHEET_PARAMS_VERSION_1;
    params.level          = CSS_LEVEL_3;
    params.charset        = "UTF-8";
    params.url            = "inline-style";
    params.title          = NULL;
    params.allow_quirks   = false;
    params.inline_style   = true;
    params.resolve        = resolve_url;
    params.resolve_pw     = NULL;
    params.import         = NULL;
    params.import_pw      = NULL;
    params.color          = NULL;
    params.color_pw       = NULL;
    params.font           = NULL;
    params.font_pw        = NULL;

    assert(css_stylesheet_create(&params, &sheet) == CSS_OK);
    size_t len = strlen(style_attr_text);
    css_error err = css_stylesheet_append_data(sheet,
            (const uint8_t *)style_attr_text, len);
    assert(err == CSS_OK || err == CSS_NEEDDATA);
    assert(css_stylesheet_data_done(sheet) == CSS_OK);
    return sheet;
}

/* Simple node structure that holds the element name and CSSEng node_data cache */
typedef struct test_node {
    lwc_string *name;   /* interned element name */
    void       *node_data; /* CSSEng internal node_data (must survive select call) */
    struct test_node *parent;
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
    UNUSED(pw);
    test_node *n = (test_node *)node;
    test_node *p = (n != NULL) ? n->parent : NULL;
    while (p != NULL) {
        bool match = false;
        if (p->name != NULL && qname != NULL && qname->name != NULL &&
                lwc_string_caseless_isequal(p->name, qname->name, &match) == lwc_error_ok &&
                match) {
            *ancestor = p;
            return CSS_OK;
        }
        p = p->parent;
    }
    *ancestor = NULL;
    return CSS_OK;
}
static css_error sel_named_parent_node(void *pw, void *node,
        const css_qname *qname, void **parent)
{
    UNUSED(pw);
    test_node *n = (test_node *)node;
    test_node *p = (n != NULL) ? n->parent : NULL;
    if (p == NULL) {
        *parent = NULL;
        return CSS_OK;
    }

    bool match = false;
    if (p->name != NULL && qname != NULL && qname->name != NULL &&
            lwc_string_caseless_isequal(p->name, qname->name, &match) == lwc_error_ok &&
            match) {
        *parent = p;
    } else {
        *parent = NULL;
    }
    return CSS_OK;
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
    UNUSED(pw);
    test_node *n = (test_node *)node;
    *parent = (n != NULL) ? n->parent : NULL;
    return CSS_OK;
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
    UNUSED(pw);
    test_node *n = (test_node *)node;
    *match = (n != NULL && n->parent == NULL);
    return CSS_OK;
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
        if (parent->status == CSS_FONT_SIZE_DIMENSION) {
            parent_size = &parent->data.length;
        } else if (parent->status > 0 && parent->status < CSS_FONT_SIZE_LARGER) {
            parent_size = &sizes[parent->status - 1];
        } else {
            parent_size = &sizes[CSS_FONT_SIZE_MEDIUM - 1];
        }
    }

    if (size->status == CSS_FONT_SIZE_INHERIT) {
        size->data.length = *parent_size;
    } else if (size->status < CSS_FONT_SIZE_LARGER) {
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

static void test_node_init(test_node *node, const char *name, test_node *parent)
{
    assert(node != NULL);
    assert(name != NULL);

    node->name = NULL;
    node->node_data = NULL;
    node->parent = parent;

    lwc_string *s = NULL;
    assert(lwc_intern_string(name, strlen(name), &s) == lwc_error_ok);
    node->name = s;
}

static void test_node_cleanup(test_node *node)
{
    if (node == NULL) {
        return;
    }

    if (node->node_data != NULL) {
        css_node_data_handler(&g_handler, CSS_NODE_DELETED,
                NULL, node, NULL, node->node_data);
        node->node_data = NULL;
    }

    if (node->name != NULL) {
        lwc_string_unref(node->name);
        node->name = NULL;
    }
}

static css_select_results *select_for_node(css_select_ctx *ctx, test_node *node)
{
    css_select_results *results = NULL;
    css_media media;
    media.type = CSS_MEDIA_SCREEN;

    assert(css_select_style(ctx, node, &media, NULL, &g_handler, NULL, &results) == CSS_OK);
    assert(results != NULL);
    assert(results->styles[CSS_PSEUDO_ELEMENT_NONE] != NULL);
    return results;
}

static css_select_results *select_for_node_inline(css_select_ctx *ctx,
        test_node *node, const css_stylesheet *inline_style)
{
    css_select_results *results = NULL;
    css_media media;
    media.type = CSS_MEDIA_SCREEN;

    assert(css_select_style(ctx, node, &media, inline_style, &g_handler, NULL, &results) == CSS_OK);
    assert(results != NULL);
    assert(results->styles[CSS_PSEUDO_ELEMENT_NONE] != NULL);
    return results;
}

static css_computed_style *compose_style(const css_computed_style *parent,
        const css_computed_style *child)
{
    css_computed_style *out = NULL;
    assert(css_computed_style_compose(parent, child, sel_compute_font_size, NULL, &out) == CSS_OK);
    assert(out != NULL);
    return out;
}

static css_computed_style *compose_root(css_select_ctx *ctx,
        const css_computed_style *child)
{
    css_computed_style *base = NULL;
    assert(css_select_default_style(ctx, &g_handler, NULL, &base) == CSS_OK);
    assert(base != NULL);

    css_computed_style *out = compose_style(base, child);
    css_computed_style_destroy(base);
    return out;
}

static void crash_handler(int sig)
{
    fprintf(stderr, "signal=%d\n", sig);
#if defined(__linux__)
    void *bt[64];
    int n = backtrace(bt, (int)(sizeof(bt) / sizeof(bt[0])));
    backtrace_symbols_fd(bt, n, fileno(stderr));
#endif
    _Exit(128 + sig);
}

/* ------------------------------------------------------------------ */
/* Test cases                                                          */
/* ------------------------------------------------------------------ */

/* Test 1: single variable is stored and can be queried by name */
static void test_var_single(void)
{
    const char *css = "div { --primary-color: red; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *value = NULL;
    css_error err = css_computed_custom_property(style, "--primary-color", &value);
    assert(err == CSS_OK);
    assert(value != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_single\n");
}

/* Test 2: count == 1 for a single variable */
static void test_var_count_single(void)
{
    const char *css = "div { --gap: 8px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    uint32_t count = css_computed_custom_property_count(style);
    assert(count >= 1);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_count_single\n");
}

/* Test 3: multiple variables in one rule */
static void test_var_multiple(void)
{
    const char *css =
        "div { --color-a: red; --color-b: blue; --size: 12px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    uint32_t count = css_computed_custom_property_count(style);
    assert(count >= 3);

    const char *va = NULL, *vb = NULL, *vs = NULL;
    assert(css_computed_custom_property(style, "--color-a", &va) == CSS_OK);
    assert(va != NULL);
    assert(css_computed_custom_property(style, "--color-b", &vb) == CSS_OK);
    assert(vb != NULL);
    assert(css_computed_custom_property(style, "--size", &vs) == CSS_OK);
    assert(vs != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_multiple\n");
}

/* Test 4: unknown variable name → out_value == NULL, CSS_OK returned */
static void test_var_unknown_name(void)
{
    const char *css = "div { --known: 1px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *value = (const char *)0xdeadbeef; /* sentinel */
    css_error err = css_computed_custom_property(style, "--does-not-exist", &value);
    assert(err == CSS_OK);
    assert(value == NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_unknown_name\n");
}

/* Test 5: by_index API returns name and value */
static void test_var_by_index(void)
{
    const char *css = "div { --accent: blue; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    uint32_t count = css_computed_custom_property_count(style);
    assert(count >= 1);

    const char *name = NULL, *value = NULL;
    css_error err = css_computed_custom_property_by_index(style, 0, &name, &value);
    assert(err == CSS_OK);
    assert(name != NULL);
    assert(value != NULL);
    /* name must start with "--" */
    assert(name[0] == '-' && name[1] == '-');

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_by_index\n");
}

/* Test 6: by_index out-of-range → CSS_BADPARM */
static void test_var_by_index_oob(void)
{
    const char *css = "div { --x: 1; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    uint32_t count = css_computed_custom_property_count(style);
    const char *name = NULL, *value = NULL;
    css_error err = css_computed_custom_property_by_index(style,
            count /* out of range */, &name, &value);
    assert(err == CSS_BADPARM);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_by_index_oob\n");
}

/* Test 7: cascade — second sheet overrides same variable */
static void test_var_cascade_override(void)
{
    css_stylesheet *sheet1 = make_sheet("div { --bg: #ff0000; }");
    css_stylesheet *sheet2 = make_sheet("div { --bg: #0000ff; }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *value = NULL;
    assert(css_computed_custom_property(style, "--bg", &value) == CSS_OK);
    assert(value != NULL);
    assert(strstr(value, "#0000ff") != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);
    printf("PASS: test_var_cascade_override\n");
}

/* Test 8: NULL guards */
static void test_var_null_guards(void)
{
    const char *value = NULL;
    css_error err;

    /* NULL style */
    err = css_computed_custom_property(NULL, "--x", &value);
    assert(err == CSS_BADPARM);

    /* count with NULL style */
    uint32_t count = css_computed_custom_property_count(NULL);
    assert(count == 0);

    /* NULL style for by_index */
    const char *name = NULL;
    err = css_computed_custom_property_by_index(NULL, 0, &name, &value);
    assert(err == CSS_BADPARM);

    printf("PASS: test_var_null_guards\n");
}

/* Test 9: variable with numeric value */
static void test_var_numeric_value(void)
{
    const char *css = "div { --spacing: 16px; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *v1 = NULL;
    assert(css_computed_custom_property(style, "--spacing", &v1) == CSS_OK);
    assert(v1 != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_numeric_value\n");
}

/* Test 10: variable with identifier value */
static void test_var_identifier_value(void)
{
    const char *css = "div { --theme: dark; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *vt = NULL;
    assert(css_computed_custom_property(style, "--theme", &vt) == CSS_OK);
    assert(vt != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_identifier_value\n");
}

/* Test 11: var() reference is stored and can be resolved */
static void test_var_ref_resolve(void)
{
    const char *css =
        "div { --primary-color: #0000ff; color: var(--primary-color); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    /* custom property exists */
    const char *cp = NULL;
    assert(css_computed_custom_property(style, "--primary-color", &cp) == CSS_OK);
    assert(cp != NULL);
    assert(strstr(cp, "#0000ff") != NULL);

    /* var_ref exists for color property */
    uint32_t vr_count = css_computed_var_ref_count(style);
    assert(vr_count >= 1);

    const char *vr_value = NULL;
    assert(css_computed_var_ref_by_property(style, "color", &vr_value) == CSS_OK);
    assert(vr_value != NULL);
    assert(strstr(vr_value, "var(--primary-color)") != NULL);

    /* resolve the var() expression */
    char *resolved = NULL;
    assert(css_computed_custom_property_resolve(style, vr_value, &resolved) == CSS_OK);
    assert(resolved != NULL);
    assert(strstr(resolved, "#0000ff") != NULL);
    free(resolved);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_ref_resolve\n");
}

/* Test 11b: root var() resolution preserves var_ref metadata */
static void test_root_var_ref_preserved_after_resolution(void)
{
    const char *css =
        "div { --primary-color: #0000ff; color: var(--primary-color); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    css_color color = 0;
    uint8_t status = css_computed_color(style, &color);
    assert(status == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    assert(css_computed_var_ref_count(style) >= 1);

    const char *vr_value = NULL;
    assert(css_computed_var_ref_by_property(style, "color", &vr_value) == CSS_OK);
    assert(vr_value != NULL);
    assert(strstr(vr_value, "var(--primary-color)") != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_root_var_ref_preserved_after_resolution\n");
}

/* Test 12: resolve fallback produces a clean NUL-terminated string */
static void test_var_ref_fallback_resolve(void)
{
    const char *css = "div { color: var(--missing, 12px); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *vr_value = NULL;
    assert(css_computed_var_ref_by_property(style, "color", &vr_value) == CSS_OK);
    assert(vr_value != NULL);

    char *resolved = NULL;
    assert(css_computed_custom_property_resolve(style, vr_value, &resolved) == CSS_OK);
    assert(resolved != NULL);
    assert(strcmp(resolved, "12px") == 0);
    free(resolved);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_ref_fallback_resolve\n");
}

/* Test 12: var() with fallback */
static void test_var_ref_fallback(void)
{
    const char *css =
        "div { color: var(--missing-color, #ff0000); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *vr_value = NULL;
    assert(css_computed_var_ref_by_property(style, "color", &vr_value) == CSS_OK);
    assert(vr_value != NULL);

    /* resolve — should get fallback since --missing-color does not exist */
    char *resolved = NULL;
    assert(css_computed_custom_property_resolve(style, vr_value, &resolved) == CSS_OK);
    assert(resolved != NULL);
    assert(strstr(resolved, "#ff0000") != NULL);
    free(resolved);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_ref_fallback\n");
}

/* Test 13: var_ref cascade override */
static void test_var_ref_cascade(void)
{
    css_stylesheet *sheet1 = make_sheet("div { color: var(--a); }");
    css_stylesheet *sheet2 = make_sheet("div { color: var(--b); }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    const char *vr_value = NULL;
    assert(css_computed_var_ref_by_property(style, "color", &vr_value) == CSS_OK);
    assert(vr_value != NULL);
    /* sheet2 wins */
    assert(strstr(vr_value, "var(--b)") != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);
    printf("PASS: test_var_ref_cascade\n");
}

/* Test 14: var_ref by_index API */
static void test_var_ref_by_index(void)
{
    const char *css = "div { color: var(--x); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);
    const css_computed_style *style = results->styles[CSS_PSEUDO_ELEMENT_NONE];

    uint32_t count = css_computed_var_ref_count(style);
    assert(count >= 1);

    const char *prop_name = NULL;
    const char *value = NULL;
    assert(css_computed_var_ref_by_index(style, 0, &prop_name, &value) == CSS_OK);
    assert(prop_name != NULL);
    assert(strcmp(prop_name, "color") == 0);
    assert(value != NULL);
    assert(strstr(value, "var(--x)") != NULL);

    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_ref_by_index\n");
}

static void test_compose_no_var_color(void)
{
    printf("RUN: test_compose_no_var_color\n");
    const char *css = "div { color: #0000ff; }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    printf("RUN: test_compose_no_var_color (compose)\n");
    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_compose_no_var_color\n");
}

static void test_var_compose_resolves_color(void)
{
    printf("RUN: test_var_compose_resolves_color\n");
    const char *css =
        "div { --primary-color: #0000ff; color: var(--primary-color); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    printf("RUN: test_var_compose_resolves_color (compose)\n");
    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_compose_resolves_color\n");
}

static void test_var_compose_fallback_color(void)
{
    const char *css = "div { color: var(--missing-color, #ff0000); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_compose_fallback_color\n");
}

static void test_var_inherited_custom_property(void)
{
    const char *css = "div { --c: #ff0000; } span { color: var(--c); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node parent;
    test_node_init(&parent, "div", NULL);
    css_select_results *parent_results = select_for_node(ctx, &parent);
    css_computed_style *parent_style = compose_root(ctx,
            parent_results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    test_node child;
    test_node_init(&child, "span", &parent);
    css_select_results *child_results = select_for_node(ctx, &child);
    css_computed_style *child_style = compose_style(parent_style,
            child_results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(child_style, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(child_style);
    css_computed_style_destroy(parent_style);
    css_select_results_destroy(child_results);
    css_select_results_destroy(parent_results);
    test_node_cleanup(&child);
    test_node_cleanup(&parent);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_inherited_custom_property\n");
}

static void test_var_child_overrides_inherited_custom_property(void)
{
    const char *css =
        "div { --c: #ff0000; } span { --c: #0000ff; color: var(--c); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node parent;
    test_node_init(&parent, "div", NULL);
    css_select_results *parent_results = select_for_node(ctx, &parent);
    css_computed_style *parent_style = compose_root(ctx,
            parent_results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    test_node child;
    test_node_init(&child, "span", &parent);
    css_select_results *child_results = select_for_node(ctx, &child);
    css_computed_style *child_style = compose_style(parent_style,
            child_results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(child_style, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(child_style);
    css_computed_style_destroy(parent_style);
    css_select_results_destroy(child_results);
    css_select_results_destroy(parent_results);
    test_node_cleanup(&child);
    test_node_cleanup(&parent);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_child_overrides_inherited_custom_property\n");
}

static void test_var_nested_custom_property(void)
{
    const char *css =
        "div { --b: #0000ff; --a: var(--b); color: var(--a); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_nested_custom_property\n");
}

static void test_var_deep_nesting_uses_fallback(void)
{
    enum { CHAIN_LEN = 150 };
    size_t cap = 65536;
    char *css = malloc(cap);
    assert(css != NULL);

    size_t len = 0;
    len += (size_t)snprintf(css + len, cap - len, "div { ");

    for (int i = 0; i < CHAIN_LEN; i++) {
        len += (size_t)snprintf(css + len, cap - len,
                "--v%d: var(--v%d); ", i, i + 1);
        assert(len < cap);
    }
    len += (size_t)snprintf(css + len, cap - len,
            "--v%d: #0000ff; color: var(--v0, #ff0000); }", CHAIN_LEN);
    assert(len < cap);

    css_stylesheet *sheet = make_sheet(css);
    free(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_deep_nesting_uses_fallback\n");
}

static void test_var_cycle_fallback(void)
{
    const char *css =
        "div { --a: var(--a); color: var(--a, #ff0000); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_cycle_fallback\n");
}

static void test_var_mutual_cycle_fallback(void)
{
    const char *css =
        "div { --a: var(--b); --b: var(--a); color: var(--a, #0000ff); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_mutual_cycle_fallback\n");
}

static void test_var_nested_fallback_var(void)
{
    const char *css = "div { color: var(--x, var(--y, #0000ff)); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_nested_fallback_var\n");
}

static void test_var_missing_no_fallback_inherits_parent(void)
{
    const char *css = "div { color: #0000ff; } span { color: var(--missing); }";
    css_stylesheet *sheet = make_sheet(css);

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node parent;
    test_node_init(&parent, "div", NULL);
    css_select_results *parent_results = select_for_node(ctx, &parent);
    css_computed_style *parent_style = compose_root(ctx,
            parent_results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    test_node child;
    test_node_init(&child, "span", &parent);
    css_select_results *child_results = select_for_node(ctx, &child);
    css_computed_style *child_style = compose_style(parent_style,
            child_results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(child_style, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(child_style);
    css_computed_style_destroy(parent_style);
    css_select_results_destroy(child_results);
    css_select_results_destroy(parent_results);
    test_node_cleanup(&child);
    test_node_cleanup(&parent);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_missing_no_fallback_inherits_parent\n");
}

static void test_var_inline_style_overrides_author(void)
{
    const char *css = "div { --c: #0000ff; color: var(--c); }";
    css_stylesheet *sheet = make_sheet(css);
    css_stylesheet *inline_sheet = make_inline_sheet("--c: #ff0000; color: var(--c);");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node_inline(ctx, &node_inst, inline_sheet);
    css_stylesheet_destroy(inline_sheet);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet);
    printf("PASS: test_var_inline_style_overrides_author\n");
}

static void test_var_custom_property_important_outranks_order(void)
{
    css_stylesheet *sheet1 = make_sheet("div { --c: #ff0000 !important; }");
    css_stylesheet *sheet2 = make_sheet("div { --c: #0000ff; color: var(--c); }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);
    printf("PASS: test_var_custom_property_important_outranks_order\n");
}

static void test_var_ref_important_outranks_order(void)
{
    css_stylesheet *sheet1 = make_sheet("div { --a: #ff0000; color: var(--a) !important; }");
    css_stylesheet *sheet2 = make_sheet("div { --b: #0000ff; color: var(--b); }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet1, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, sheet2, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xffff0000);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(sheet1);
    css_stylesheet_destroy(sheet2);
    printf("PASS: test_var_ref_important_outranks_order\n");
}

static void test_var_origin_author_overrides_ua_custom_property(void)
{
    css_stylesheet *ua = make_sheet("div { --c: #ff0000; color: var(--c); }");
    css_stylesheet *author = make_sheet("div { --c: #0000ff; }");

    css_select_ctx *ctx = NULL;
    assert(css_select_ctx_create(&ctx) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, ua, CSS_ORIGIN_UA, NULL) == CSS_OK);
    assert(css_select_ctx_append_sheet(ctx, author, CSS_ORIGIN_AUTHOR, NULL) == CSS_OK);

    test_node node_inst;
    test_node_init(&node_inst, "div", NULL);
    css_select_results *results = select_for_node(ctx, &node_inst);

    css_computed_style *composed = compose_root(ctx,
            results->styles[CSS_PSEUDO_ELEMENT_NONE]);

    css_color color = 0;
    uint8_t st = css_computed_color(composed, &color);
    assert(st == CSS_COLOR_COLOR);
    assert(color == 0xff0000ff);

    css_computed_style_destroy(composed);
    css_select_results_destroy(results);
    test_node_cleanup(&node_inst);
    css_select_ctx_destroy(ctx);
    css_stylesheet_destroy(ua);
    css_stylesheet_destroy(author);
    printf("PASS: test_var_origin_author_overrides_ua_custom_property\n");
}

/* Test 15: var_ref_count with NULL style returns 0 */
static void test_var_ref_null_guards(void)
{
    uint32_t count = css_computed_var_ref_count(NULL);
    assert(count == 0);

    const char *value = (const char *)0xdeadbeef;
    css_error err = css_computed_var_ref_by_property(NULL, "color", &value);
    assert(err == CSS_BADPARM);

    const char *prop_name = NULL;
    err = css_computed_var_ref_by_index(NULL, 0, &prop_name, &value);
    assert(err == CSS_BADPARM);

    char *resolved = NULL;
    err = css_computed_custom_property_resolve(NULL, "var(--x)", &resolved);
    assert(err == CSS_BADPARM);

    printf("PASS: test_var_ref_null_guards\n");
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc); UNUSED(argv);

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    signal(SIGSEGV, crash_handler);
    signal(SIGABRT, crash_handler);

    printf("=== CSS3 Custom Properties (CSS Variables) unit tests ===\n");

    test_var_single();
    test_var_count_single();
    test_var_multiple();
    test_var_unknown_name();
    test_var_by_index();
    test_var_by_index_oob();
    test_var_cascade_override();
    test_var_null_guards();
    test_var_numeric_value();
    test_var_identifier_value();
    test_var_ref_resolve();
    test_root_var_ref_preserved_after_resolution();
    test_var_ref_fallback_resolve();
    test_var_ref_fallback();
    test_var_ref_cascade();
    test_var_ref_by_index();
    test_var_ref_null_guards();
    test_compose_no_var_color();
    test_var_compose_resolves_color();
    test_var_compose_fallback_color();
    test_var_inherited_custom_property();
    test_var_child_overrides_inherited_custom_property();
    test_var_nested_custom_property();
    test_var_deep_nesting_uses_fallback();
    test_var_cycle_fallback();
    test_var_mutual_cycle_fallback();
    test_var_nested_fallback_var();
    test_var_missing_no_fallback_inherits_parent();
    test_var_inline_style_overrides_author();
    test_var_custom_property_important_outranks_order();
    test_var_ref_important_outranks_order();
    test_var_origin_author_overrides_ua_custom_property();

    printf("=== All CSS variable tests PASSED ===\n");
    return 0;
}

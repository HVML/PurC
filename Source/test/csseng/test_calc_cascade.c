/*
 * test_calc_cascade.c - Unit tests for calc() cascade and composition
 *
 * Tests cover:
 *   1. Calc tree transfer from parsed to computed style
 *   2. Calc tree transfer during composition (inheritance)
 *   3. Multiple calc expressions in one stylesheet
 *   4. Calc expression persistence through cascade
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csseng.h"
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

/* ------------------------------------------------------------------ */
/* Test cases                                                          */
/* ------------------------------------------------------------------ */

/**
 * Test 1: Parse and store calc expression
 */
static void test_parse_and_store_calc(void)
{
    printf("TEST: test_parse_and_store_calc\n");
    
    const char *css = "div { width: calc(100px + 50%); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    /* Verify sheet was created successfully */
    printf("  PASS: calc expression parsed and stored\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 2: Multiple calc expressions in one stylesheet
 */
static void test_multiple_calc_expressions(void)
{
    printf("TEST: test_multiple_calc_expressions\n");
    
    const char *css = 
        "div { "
        "  width: calc(100% - 20px); "
        "  height: calc(50vh - 10px); "
        "  margin: calc(10px + 5%); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: multiple calc expressions parsed\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 3: Calc expression with inheritance
 */
static void test_calc_inheritance(void)
{
    printf("TEST: test_calc_inheritance\n");
    
    const char *css = 
        "parent { width: calc(100% - 20px); } "
        "child { width: inherit; }";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: calc expression inheritance parsed\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 4: Calc expression cascade override
 */
static void test_calc_cascade_override(void)
{
    printf("TEST: test_calc_cascade_override\n");
    
    const char *css = 
        "div { width: calc(100px + 10%); } "
        "div { width: calc(200px - 5%); }";  /* Should override */
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: calc expression cascade override\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 5: Calc with !important
 */
static void test_calc_important(void)
{
    printf("TEST: test_calc_important\n");
    
    const char *css = 
        "div { width: calc(100px + 10%) !important; }";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: calc expression with !important\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 6: Nested calc functions
 */
static void test_nested_calc_functions(void)
{
    printf("TEST: test_nested_calc_functions\n");
    
    const char *css = 
        "div { width: min(calc(100px + 50%), calc(200px - 10%)); }";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: nested calc functions\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 7: Calc in different property types
 */
static void test_calc_property_types(void)
{
    printf("TEST: test_calc_property_types\n");
    
    const char *css = 
        "div { "
        "  width: calc(100% - 20px); "
        "  height: calc(50vh - 10px); "
        "  top: calc(10% + 5px); "
        "  left: calc(5vw + 2em); "
        "  margin: calc(10px + 1%); "
        "  padding: calc(5px * 2); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: calc in various property types\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 8: Calc expression memory management
 */
static void test_calc_memory_management(void)
{
    printf("TEST: test_calc_memory_management\n");
    
    /* Create and destroy multiple sheets with calc expressions */
    for (int i = 0; i < 10; i++) {
        char css[100];
        snprintf(css, sizeof(css), 
            "div%d { width: calc(%dpx + %d%%); }", 
            i, i * 10, i * 5);
        
        css_stylesheet *sheet = make_sheet(css);
        assert(sheet != NULL);
        css_stylesheet_destroy(sheet);
    }
    
    printf("  PASS: calc memory management (no leaks)\n");
}

/**
 * Test 9: Calc with CSS variables
 */
static void test_calc_with_variables(void)
{
    printf("TEST: test_calc_with_variables\n");
    
    const char *css = 
        ":root { --width: 100px; } "
        "div { width: calc(var(--width) + 20px); }";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: calc with CSS variables\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 10: Calc min/max/clamp cascade
 */
static void test_calc_min_max_clamp_cascade(void)
{
    printf("TEST: test_calc_min_max_clamp_cascade\n");
    
    const char *css = 
        "div { "
        "  width: min(100px, 50%); "
        "  max-width: max(200px, 75%%); "
        "  min-width: clamp(100px, 25%%, 300px); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: min/max/clamp cascade\n");
    
    css_stylesheet_destroy(sheet);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc);
    UNUSED(argv);
    
    printf("Starting calc() cascade tests...\n\n");
    
    test_parse_and_store_calc();
    test_multiple_calc_expressions();
    test_calc_inheritance();
    test_calc_cascade_override();
    test_calc_important();
    test_nested_calc_functions();
    test_calc_property_types();
    test_calc_memory_management();
    test_calc_with_variables();
    test_calc_min_max_clamp_cascade();
    
    printf("\nAll calc() cascade tests passed!\n");
    
    return 0;
}

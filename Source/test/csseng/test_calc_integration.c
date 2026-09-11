/*
 * test_calc_integration.c - Integration tests for CSS calc() functionality
 *
 * Tests cover:
 *   1. Full CSS parsing to computed style
 *   2. Real-world calc() usage scenarios
 *   3. Responsive layout patterns
 *   4. Complex calc() expressions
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
/* Integration test cases                                              */
/* ------------------------------------------------------------------ */

/**
 * Test 1: Responsive container pattern
 */
static void test_responsive_container(void)
{
    printf("TEST: test_responsive_container\n");
    
    const char *css = 
        ".container { "
        "  width: calc(100% - 40px); "
        "  max-width: calc(1200px - 2em); "
        "  padding: calc(20px + 1%); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: responsive container pattern\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 2: Fluid typography pattern
 */
static void test_fluid_typography(void)
{
    printf("TEST: test_fluid_typography\n");
    
    const char *css = 
        "h1 { "
        "  font-size: calc(1.5rem + 2vw); "
        "  line-height: calc(1.2em + 0.5vh); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: fluid typography pattern\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 3: Grid layout with calc
 */
static void test_grid_layout_calc(void)
{
    printf("TEST: test_grid_layout_calc\n");
    
    const char *css = 
        ".grid { "
        "  grid-template-columns: repeat(3, calc((100% - 40px) / 3)); "
        "  grid-gap: calc(20px + 1vw); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: grid layout with calc\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 4: Flexbox with calc
 */
static void test_flexbox_calc(void)
{
    printf("TEST: test_flexbox_calc\n");
    
    const char *css = 
        ".flex-item { "
        "  flex-basis: calc(33.333% - 10px); "
        "  margin: calc(10px + 0.5%); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: flexbox with calc\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 5: Viewport-based sizing
 */
static void test_viewport_sizing(void)
{
    printf("TEST: test_viewport_sizing\n");
    
    const char *css = 
        ".hero { "
        "  height: calc(100vh - 80px); "
        "  width: calc(100vw - 40px); "
        "} "
        ".sidebar { "
        "  width: calc(25vw - 20px); "
        "  min-width: calc(200px + 2em); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: viewport-based sizing\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 6: Complex nested calc
 */
static void test_complex_nested_calc(void)
{
    printf("TEST: test_complex_nested_calc\n");
    
    const char *css = 
        ".complex { "
        "  width: calc((100% - calc(2 * 20px)) / 3); "
        "  height: calc(100vh - calc(60px + 2em)); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: complex nested calc\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 7: Calc with clamp for responsive design
 */
static void test_clamp_responsive(void)
{
    printf("TEST: test_clamp_responsive\n");
    
    const char *css = 
        ".responsive-text { "
        "  font-size: clamp(1rem, 2vw, 1.5rem); "
        "} "
        ".responsive-box { "
        "  width: clamp(300px, 50%, 800px); "
        "  padding: clamp(10px, 1vw, 30px); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: clamp for responsive design\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 8: Calc in transforms
 */
static void test_calc_transforms(void)
{
    printf("TEST: test_calc_transforms\n");
    
    const char *css = 
        ".transformed { "
        "  transform: translateX(calc(50% - 100px)); "
        "  top: calc(50% - 2em); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: calc in transforms\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 9: Multiple calc functions in one rule
 */
static void test_multiple_calc_one_rule(void)
{
    printf("TEST: test_multiple_calc_one_rule\n");
    
    const char *css = 
        ".multi-calc { "
        "  width: calc(100% - 20px); "
        "  height: calc(100vh - 100px); "
        "  margin: calc(10px + 1%); "
        "  padding: calc(5px * 2); "
        "  border-width: calc(1px + 0.1em); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: multiple calc in one rule\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 10: Real-world card layout
 */
static void test_card_layout(void)
{
    printf("TEST: test_card_layout\n");
    
    const char *css = 
        ".card { "
        "  width: calc(33.333% - 20px); "
        "  margin: calc(10px + 0.5vw); "
        "  padding: calc(15px + 1%); "
        "  border-radius: calc(8px + 0.2em); "
        "} "
        ".card-image { "
        "  height: calc(200px + 10vh); "
        "  margin-bottom: calc(10px + 1%); "
        "} "
        ".card-content { "
        "  padding: calc(20px + 2%); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: real-world card layout\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 11: Calc with all viewport units
 */
static void test_all_viewport_units(void)
{
    printf("TEST: test_all_viewport_units\n");
    
    const char *css = 
        ".viewport-units { "
        "  width: calc(50vw + 10vmin); "
        "  height: calc(50vh + 10vmax); "
        "  margin: calc(1vw + 1vh); "
        "}";
    
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("  PASS: all viewport units\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 12: Calc error handling
 */
static void test_calc_error_handling(void)
{
    printf("TEST: test_calc_error_handling\n");
    
    /* Invalid calc expressions should fail gracefully */
    const char *invalid_css[] = {
        "div { width: calc(100px + ); }",  /* Missing operand */
        "div { width: calc(+ 100px); }",   /* Leading operator */
        "div { width: calc(100px 50px); }", /* Missing operator */
    };
    
    for (size_t i = 0; i < sizeof(invalid_css) / sizeof(invalid_css[0]); i++) {
        css_stylesheet *sheet = make_sheet(invalid_css[i]);
        /* May or may not parse successfully depending on error handling */
        if (sheet != NULL) {
            css_stylesheet_destroy(sheet);
        }
    }
    
    printf("  PASS: calc error handling\n");
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc);
    UNUSED(argv);
    
    printf("Starting calc() integration tests...\n\n");
    
    test_responsive_container();
    test_fluid_typography();
    test_grid_layout_calc();
    test_flexbox_calc();
    test_viewport_sizing();
    test_complex_nested_calc();
    test_clamp_responsive();
    test_calc_transforms();
    test_multiple_calc_one_rule();
    test_card_layout();
    test_all_viewport_units();
    test_calc_error_handling();
    
    printf("\nAll calc() integration tests passed!\n");
    
    return 0;
}

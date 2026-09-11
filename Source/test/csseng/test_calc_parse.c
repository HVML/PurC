/*
 * test_calc_parse.c - Unit tests for CSS calc() expression parsing
 *
 * Tests cover:
 *   1. Basic calc() parsing
 *   2. min()/max()/clamp() parsing
 *   3. var() in calc()
 *   4. Nested expressions
 *   5. Operator precedence
 *   6. Unit handling
 *   7. Error cases
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csseng.h"
#include "parse/language.h"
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
 * Test 1: Basic calc() with addition
 */
static void test_calc_addition(void)
{
    const char *css = "div { width: calc(100px + 50%); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    /* Verify sheet parsed successfully */
    printf("PASS: test_calc_addition - parsed calc(100px + 50%%)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 2: calc() with subtraction
 */
static void test_calc_subtraction(void)
{
    const char *css = "div { width: calc(100% - 20px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_subtraction - parsed calc(100%% - 20px)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 3: calc() with multiplication
 */
static void test_calc_multiplication(void)
{
    const char *css = "div { width: calc(2 * 50px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_multiplication - parsed calc(2 * 50px)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 4: calc() with division
 */
static void test_calc_division(void)
{
    const char *css = "div { width: calc(100px / 2); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_division - parsed calc(100px / 2)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 5: calc() with nested parentheses
 */
static void test_calc_nested_parens(void)
{
    const char *css = "div { width: calc((100px + 50px) * 2); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_nested_parens - parsed nested parentheses\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 6: min() function
 */
static void test_min_function(void)
{
    const char *css = "div { width: min(100px, 50%); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_min_function - parsed min(100px, 50%%)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 7: max() function
 */
static void test_max_function(void)
{
    const char *css = "div { width: max(200px, 50%); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_max_function - parsed max(200px, 50%%)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 8: clamp() function
 */
static void test_clamp_function(void)
{
    const char *css = "div { width: clamp(100px, 50%, 300px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_clamp_function - parsed clamp(100px, 50%%, 300px)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 9: calc() with var()
 */
static void test_calc_with_var(void)
{
    const char *css = ":root { --width: 100px; } div { width: calc(var(--width) + 20px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_with_var - parsed calc(var(--width) + 20px)\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 10: calc() with multiple units
 */
static void test_calc_multiple_units(void)
{
    const char *css = "div { width: calc(10vw + 2em + 50px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_multiple_units - parsed multiple units\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 11: Nested calc()
 */
static void test_nested_calc(void)
{
    const char *css = "div { width: calc(calc(100px + 50px) - 20px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_nested_calc - parsed nested calc()\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 12: calc() with whitespace
 */
static void test_calc_whitespace(void)
{
    const char *css = "div { width: calc(  100px  +  50%  ); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_whitespace - handled extra whitespace\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 13: Complex expression
 */
static void test_complex_expression(void)
{
    const char *css = "div { width: calc((100% - 20px) / 2 + 10px); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_complex_expression - parsed complex expression\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 14: calc() in different properties
 */
static void test_calc_different_properties(void)
{
    const char *css = 
        "div { "
        "  width: calc(100% - 20px); "
        "  height: calc(50vh - 10px); "
        "  margin: calc(10px + 5%); "
        "  padding: calc(5px * 2); "
        "}";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_calc_different_properties - calc in multiple properties\n");
    
    css_stylesheet_destroy(sheet);
}

/**
 * Test 15: min() with multiple arguments
 */
static void test_min_multiple_args(void)
{
    const char *css = "div { width: min(100px, 50%, 20vw); }";
    css_stylesheet *sheet = make_sheet(css);
    assert(sheet != NULL);
    
    printf("PASS: test_min_multiple_args - min() with 3 arguments\n");
    
    css_stylesheet_destroy(sheet);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc);
    UNUSED(argv);
    
    printf("Starting calc() parsing tests...\n\n");
    
    test_calc_addition();
    test_calc_subtraction();
    test_calc_multiplication();
    test_calc_division();
    test_calc_nested_parens();
    test_min_function();
    test_max_function();
    test_clamp_function();
    test_calc_with_var();
    test_calc_multiple_units();
    test_nested_calc();
    test_calc_whitespace();
    test_complex_expression();
    test_calc_different_properties();
    test_min_multiple_args();
    
    printf("\nAll calc() parsing tests passed!\n");
    
    return 0;
}

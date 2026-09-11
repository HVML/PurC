/*
 * test_calc_performance.c - Performance tests for CSS calc() functionality
 *
 * Tests measure:
 *   1. Parse performance
 *   2. Evaluate performance
 *   3. Tree copy performance
 *   4. Memory usage
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "csseng.h"
#include "parse/language.h"
#include "testutils.h"

/* ------------------------------------------------------------------ */
/* Performance measurement helpers                                     */
/* ------------------------------------------------------------------ */

static double get_time_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

static void print_performance(const char *test_name, double elapsed_ms, 
                              long iterations)
{
    double avg_ms = elapsed_ms / iterations;
    printf("  %s: %.3f ms total, %.6f ms/iter, %.2f iter/sec\n",
           test_name, elapsed_ms, avg_ms, 
           iterations / (elapsed_ms / 1000.0));
}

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
/* Performance test cases                                              */
/* ------------------------------------------------------------------ */

/**
 * Test 1: Parse performance - simple calc
 */
static void perf_parse_simple_calc(void)
{
    printf("PERF: parse_simple_calc\n");
    
    const char *css = "div { width: calc(100px + 50%); }";
    long iterations = 10000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css_stylesheet *sheet = make_sheet(css);
        css_stylesheet_destroy(sheet);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("parse_simple_calc", elapsed, iterations);
}

/**
 * Test 2: Parse performance - complex calc
 */
static void perf_parse_complex_calc(void)
{
    printf("PERF: parse_complex_calc\n");
    
    const char *css = "div { width: calc((100% - 20px) / 2 + 10px); }";
    long iterations = 10000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css_stylesheet *sheet = make_sheet(css);
        css_stylesheet_destroy(sheet);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("parse_complex_calc", elapsed, iterations);
}

/**
 * Test 3: Parse performance - min/max/clamp
 */
static void perf_parse_min_max_clamp(void)
{
    printf("PERF: parse_min_max_clamp\n");
    
    const char *css = "div { width: clamp(100px, 50%, 300px); }";
    long iterations = 10000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css_stylesheet *sheet = make_sheet(css);
        css_stylesheet_destroy(sheet);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("parse_min_max_clamp", elapsed, iterations);
}

/**
 * Test 4: Evaluate performance - simple dimension
 */
static void perf_evaluate_dimension(void)
{
    printf("PERF: evaluate_dimension\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 100 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_PX
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    long iterations = 100000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css__calc_evaluate(&node, &ctx, &result, &unit);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("evaluate_dimension", elapsed, iterations);
}

/**
 * Test 5: Evaluate performance - operator
 */
static void perf_evaluate_operator(void)
{
    printf("PERF: evaluate_operator\n");
    
    css_calc_node left = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 100 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_PX
        }
    };
    
    css_calc_node right = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 50 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_PX
        }
    };
    
    css_calc_node op_node = {
        .type = CSS_CALC_NODE_OPERATOR,
        .data.op = {
            .op = '+',
            .left = &left,
            .right = &right
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    long iterations = 100000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css__calc_evaluate(&op_node, &ctx, &result, &unit);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("evaluate_operator", elapsed, iterations);
}

/**
 * Test 6: Deep copy performance
 */
static void perf_deep_copy(void)
{
    printf("PERF: deep_copy\n");
    
    /* Create a moderately complex tree */
    css_calc_node *root = NULL;
    {
        css_calc_node *left = calloc(1, sizeof(css_calc_node));
        left->type = CSS_CALC_NODE_DIMENSION;
        left->data.dimension.value = 100 * (1 << CSS_RADIX_POINT);
        left->data.dimension.unit = CSS_UNIT_PX;
        
        css_calc_node *right = calloc(1, sizeof(css_calc_node));
        right->type = CSS_CALC_NODE_DIMENSION;
        right->data.dimension.value = 50 * (1 << CSS_RADIX_POINT);
        right->data.dimension.unit = CSS_UNIT_PX;
        
        root = calloc(1, sizeof(css_calc_node));
        root->type = CSS_CALC_NODE_OPERATOR;
        root->data.op.op = '+';
        root->data.op.left = left;
        root->data.op.right = right;
    }
    
    long iterations = 10000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css_calc_node *copy = css__calc_deep_copy(root);
        css__calc_destroy(copy);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("deep_copy", elapsed, iterations);
    
    css__calc_destroy(root);
}

/**
 * Test 7: Equality comparison performance
 */
static void perf_equality_comparison(void)
{
    printf("PERF: equality_comparison\n");
    
    css_calc_node *a = calloc(1, sizeof(css_calc_node));
    a->type = CSS_CALC_NODE_DIMENSION;
    a->data.dimension.value = 100 * (1 << CSS_RADIX_POINT);
    a->data.dimension.unit = CSS_UNIT_PX;
    
    css_calc_node *b = css__calc_deep_copy(a);
    
    long iterations = 100000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css__calc_is_equal(a, b);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("equality_comparison", elapsed, iterations);
    
    css__calc_destroy(a);
    css__calc_destroy(b);
}

/**
 * Test 8: Memory allocation stress test
 */
static void perf_memory_stress(void)
{
    printf("PERF: memory_stress\n");
    
    long iterations = 1000;
    double start = get_time_ms();
    
    for (long i = 0; i < iterations; i++) {
        char css[200];
        snprintf(css, sizeof(css),
            ".test%d { width: calc(%dpx + %d%%); height: calc(%dvh - %dpx); }",
            i, i * 10, i % 100, i % 100, i * 5);
        
        css_stylesheet *sheet = make_sheet(css);
        css_stylesheet_destroy(sheet);
    }
    
    double elapsed = get_time_ms() - start;
    
    print_performance("memory_stress", elapsed, iterations);
}

/**
 * Test 9: Large stylesheet with many calc expressions
 */
static void perf_large_stylesheet(void)
{
    printf("PERF: large_stylesheet\n");
    
    /* Build a large CSS with many calc expressions */
    char *css = malloc(100000);
    char *p = css;
    char *end = css + 100000;
    
    for (int i = 0; i < 500 && p < end - 100; i++) {
        int written = snprintf(p, end - p,
            ".class%d { width: calc(100%% - %dpx); margin: calc(%dpx + 1%%); }\n",
            i, i * 2, i * 5);
        p += written;
    }
    
    long iterations = 100;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css_stylesheet *sheet = make_sheet(css);
        css_stylesheet_destroy(sheet);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("large_stylesheet", elapsed, iterations);
    
    free(css);
}

/**
 * Test 10: Nested calc performance
 */
static void perf_nested_calc(void)
{
    printf("PERF: nested_calc\n");
    
    const char *css = "div { width: calc(calc(100px + 50px) - calc(20px + 10px)); }";
    long iterations = 5000;
    
    double start = get_time_ms();
    for (long i = 0; i < iterations; i++) {
        css_stylesheet *sheet = make_sheet(css);
        css_stylesheet_destroy(sheet);
    }
    double elapsed = get_time_ms() - start;
    
    print_performance("nested_calc", elapsed, iterations);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc);
    UNUSED(argv);
    
    printf("Starting calc() performance tests...\n");
    printf("Note: Times are in milliseconds, lower is better\n\n");
    
    perf_parse_simple_calc();
    perf_parse_complex_calc();
    perf_parse_min_max_clamp();
    perf_evaluate_dimension();
    perf_evaluate_operator();
    perf_deep_copy();
    perf_equality_comparison();
    perf_memory_stress();
    perf_large_stylesheet();
    perf_nested_calc();
    
    printf("\nAll performance tests completed!\n");
    
    return 0;
}

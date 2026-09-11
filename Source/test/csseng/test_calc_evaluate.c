/*
 * test_calc_evaluate.c - Unit tests for CSS calc() expression evaluation
 *
 * Note: css__calc_evaluate() returns raw values and units.
 * Actual unit conversion (vw->px, em->px, etc.) happens during rendering.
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
/* Test cases                                                          */
/* ------------------------------------------------------------------ */

/**
 * Test 1: Evaluate simple number
 */
static void test_evaluate_number(void)
{
    printf("TEST: test_evaluate_number\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_NUMBER,
        .data.number = 100 * (1 << CSS_RADIX_POINT)
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(unit == CSS_UNIT_PX);
    
    printf("  PASS: number evaluated to %d px\n", result);
}

/**
 * Test 2: Evaluate dimension (px)
 */
static void test_evaluate_dimension_px(void)
{
    printf("TEST: test_evaluate_dimension_px\n");
    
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
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(unit == CSS_UNIT_PX);
    assert(result == 100 * (1 << CSS_RADIX_POINT));
    
    printf("  PASS: 100px evaluated correctly\n");
}

/**
 * Test 3: Evaluate vw unit (returns raw value, conversion at render time)
 */
static void test_evaluate_vw(void)
{
    printf("TEST: test_evaluate_vw\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 50 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_VW
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    
    /* Returns raw value and unit */
    assert(result == 50 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_VW);
    
    printf("  PASS: 50vw returned with unit\n");
}

/**
 * Test 4: Evaluate vh unit
 */
static void test_evaluate_vh(void)
{
    printf("TEST: test_evaluate_vh\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 25 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_VH
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    
    assert(result == 25 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_VH);
    
    printf("  PASS: 25vh returned with unit\n");
}

/**
 * Test 5: Evaluate em unit
 */
static void test_evaluate_em(void)
{
    printf("TEST: test_evaluate_em\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 2 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_EM
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    
    assert(result == 2 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_EM);
    
    printf("  PASS: 2em returned with unit\n");
}

/**
 * Test 6: Evaluate rem unit
 */
static void test_evaluate_rem(void)
{
    printf("TEST: test_evaluate_rem\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 3 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_REM
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    
    assert(result == 3 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_REM);
    
    printf("  PASS: 3rem returned with unit\n");
}

/**
 * Test 7: Evaluate percentage
 */
static void test_evaluate_percentage(void)
{
    printf("TEST: test_evaluate_percentage\n");
    
    css_calc_node node = {
        .type = CSS_CALC_NODE_PERCENTAGE,
        .data.percentage = 50 * (1 << CSS_RADIX_POINT)  /* 50% */
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    
    assert(unit == CSS_UNIT_PCT);
    
    printf("  PASS: 50%% returned as percentage\n");
}

/**
 * Test 8: Evaluate addition operator
 */
static void test_evaluate_addition(void)
{
    printf("TEST: test_evaluate_addition\n");
    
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
    
    css_error err = css__calc_evaluate(&op_node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(unit == CSS_UNIT_PX);
    assert(result == 150 * (1 << CSS_RADIX_POINT));
    
    printf("  PASS: 100px + 50px = 150px\n");
}

/**
 * Test 9: Evaluate subtraction operator
 */
static void test_evaluate_subtraction(void)
{
    printf("TEST: test_evaluate_subtraction\n");
    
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
            .value = 30 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_PX
        }
    };
    
    css_calc_node op_node = {
        .type = CSS_CALC_NODE_OPERATOR,
        .data.op = {
            .op = '-',
            .left = &left,
            .right = &right
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&op_node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(result == 70 * (1 << CSS_RADIX_POINT));
    
    printf("  PASS: 100px - 30px = 70px\n");
}

/**
 * Test 10: Evaluate multiplication operator
 */
static void test_evaluate_multiplication(void)
{
    printf("TEST: test_evaluate_multiplication\n");
    
    css_calc_node left = {
        .type = CSS_CALC_NODE_NUMBER,
        .data.number = 2 * (1 << CSS_RADIX_POINT)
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
            .op = '*',
            .left = &left,
            .right = &right
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&op_node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(result == 100 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_PX);
    
    printf("  PASS: 2 * 50px = 100px\n");
}

/**
 * Test 11: Evaluate division operator
 */
static void test_evaluate_division(void)
{
    printf("TEST: test_evaluate_division\n");
    
    css_calc_node left = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = {
            .value = 100 * (1 << CSS_RADIX_POINT),
            .unit = CSS_UNIT_PX
        }
    };
    
    css_calc_node right = {
        .type = CSS_CALC_NODE_NUMBER,
        .data.number = 2 * (1 << CSS_RADIX_POINT)
    };
    
    css_calc_node op_node = {
        .type = CSS_CALC_NODE_OPERATOR,
        .data.op = {
            .op = '/',
            .left = &left,
            .right = &right
        }
    };
    
    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;
    
    css_error err = css__calc_evaluate(&op_node, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(result == 50 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_PX);
    
    printf("  PASS: 100px / 2 = 50px\n");
}

/**
 * Test 12: Evaluate min() function
 */
static void test_evaluate_min(void)
{
    printf("TEST: test_evaluate_min\n");

    css_calc_node a = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 100 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node b = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 50 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node *args[2] = { &a, &b };
    css_calc_node fn = {
        .type = CSS_CALC_NODE_FUNCTION,
        .data.function = { .func = CSS_CALC_FUNC_MIN,
                           .args = (void **) args, .nargs = 2 }
    };

    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;

    css_error err = css__calc_evaluate(&fn, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(result == 50 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_PX);

    printf("  PASS: min(100px, 50px) = 50px\n");
}

/**
 * Test 13: Evaluate max() function
 */
static void test_evaluate_max(void)
{
    printf("TEST: test_evaluate_max\n");

    css_calc_node a = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 100 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node b = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 50 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node *args[2] = { &a, &b };
    css_calc_node fn = {
        .type = CSS_CALC_NODE_FUNCTION,
        .data.function = { .func = CSS_CALC_FUNC_MAX,
                           .args = (void **) args, .nargs = 2 }
    };

    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;

    css_error err = css__calc_evaluate(&fn, &ctx, &result, &unit);
    assert(err == CSS_OK);
    assert(result == 100 * (1 << CSS_RADIX_POINT));
    assert(unit == CSS_UNIT_PX);

    printf("  PASS: max(100px, 50px) = 100px\n");
}

/**
 * Test 14: Evaluate clamp() function across the three branches
 */
static void test_evaluate_clamp(void)
{
    printf("TEST: test_evaluate_clamp\n");

    css_calc_node lo = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 100 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node hi = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 300 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };

    css_calc_context ctx = {0};
    int32_t result = 0;
    uint32_t unit = 0;

    /* value below lower bound -> lower bound */
    css_calc_node v_low = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 50 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node *args_low[3] = { &lo, &v_low, &hi };
    css_calc_node fn_low = {
        .type = CSS_CALC_NODE_FUNCTION,
        .data.function = { .func = CSS_CALC_FUNC_CLAMP,
                           .args = (void **) args_low, .nargs = 3 }
    };
    assert(css__calc_evaluate(&fn_low, &ctx, &result, &unit) == CSS_OK);
    assert(result == 100 * (1 << CSS_RADIX_POINT));

    /* value within range -> value */
    css_calc_node v_mid = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 200 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node *args_mid[3] = { &lo, &v_mid, &hi };
    css_calc_node fn_mid = {
        .type = CSS_CALC_NODE_FUNCTION,
        .data.function = { .func = CSS_CALC_FUNC_CLAMP,
                           .args = (void **) args_mid, .nargs = 3 }
    };
    assert(css__calc_evaluate(&fn_mid, &ctx, &result, &unit) == CSS_OK);
    assert(result == 200 * (1 << CSS_RADIX_POINT));

    /* value above upper bound -> upper bound */
    css_calc_node v_high = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 400 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node *args_high[3] = { &lo, &v_high, &hi };
    css_calc_node fn_high = {
        .type = CSS_CALC_NODE_FUNCTION,
        .data.function = { .func = CSS_CALC_FUNC_CLAMP,
                           .args = (void **) args_high, .nargs = 3 }
    };
    assert(css__calc_evaluate(&fn_high, &ctx, &result, &unit) == CSS_OK);
    assert(result == 300 * (1 << CSS_RADIX_POINT));

    printf("  PASS: clamp() lower/within/upper branches\n");
}

static void test_evaluate_mixed_percentage_and_px(void)
{
    printf("TEST: test_evaluate_mixed_percentage_and_px\n");
    css_calc_node pct = {
        .type = CSS_CALC_NODE_PERCENTAGE,
        .data.percentage = 50 * (1 << CSS_RADIX_POINT)
    };
    css_calc_node px = {
        .type = CSS_CALC_NODE_DIMENSION,
        .data.dimension = { .value = 10 * (1 << CSS_RADIX_POINT),
                            .unit = CSS_UNIT_PX }
    };
    css_calc_node expr = {
        .type = CSS_CALC_NODE_OPERATOR,
        .data.op = { .op = '-', .left = &pct, .right = &px }
    };
    css_calc_context ctx = { .cblock_width = 200 };
    int32_t result = 0;
    uint32_t unit = 0;
    assert(css__calc_evaluate(&expr, &ctx, &result, &unit) == CSS_OK);
    assert(unit == CSS_UNIT_PX);
    assert(result == 90 * (1 << CSS_RADIX_POINT));
    printf("  PASS: calc(50%% - 10px) resolves to 90px on a 200px basis\n");
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc);
    UNUSED(argv);
    
    printf("Starting calc() evaluation tests...\n\n");
    
    test_evaluate_number();
    test_evaluate_dimension_px();
    test_evaluate_vw();
    test_evaluate_vh();
    test_evaluate_em();
    test_evaluate_rem();
    test_evaluate_percentage();
    test_evaluate_addition();
    test_evaluate_subtraction();
    test_evaluate_multiplication();
    test_evaluate_division();
    test_evaluate_min();
    test_evaluate_max();
    test_evaluate_clamp();
    test_evaluate_mixed_percentage_and_px();
    
    printf("\nAll calc() evaluation tests passed!\n");
    
    return 0;
}

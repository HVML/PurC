/*
 * test_calc_tree_ops.c - Unit tests for calc expression tree operations
 *
 * Tests cover:
 *   1. Tree deep copy
 *   2. Tree equality comparison
 *   3. Tree destruction
 *   4. Memory management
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
/* Helper to create simple calc nodes                                  */
/* ------------------------------------------------------------------ */

static css_calc_node *create_number_node(int32_t value)
{
    css_calc_node *node = calloc(1, sizeof(css_calc_node));
    if (node == NULL) return NULL;
    
    node->type = CSS_CALC_NODE_NUMBER;
    node->data.number = value;
    return node;
}

static css_calc_node *create_dimension_node(int32_t value, uint32_t unit)
{
    css_calc_node *node = calloc(1, sizeof(css_calc_node));
    if (node == NULL) return NULL;
    
    node->type = CSS_CALC_NODE_DIMENSION;
    node->data.dimension.value = value;
    node->data.dimension.unit = unit;
    return node;
}

static css_calc_node *create_operator_node(char op, 
        css_calc_node *left, css_calc_node *right)
{
    css_calc_node *node = calloc(1, sizeof(css_calc_node));
    if (node == NULL) return NULL;
    
    node->type = CSS_CALC_NODE_OPERATOR;
    node->data.op.op = op;
    node->data.op.left = left;
    node->data.op.right = right;
    return node;
}

/* ------------------------------------------------------------------ */
/* Test cases                                                          */
/* ------------------------------------------------------------------ */

/**
 * Test 1: Deep copy of number node
 */
static void test_deep_copy_number(void)
{
    printf("TEST: test_deep_copy_number\n");
    
    css_calc_node *original = create_number_node(100 * (1 << CSS_RADIX_POINT));
    assert(original != NULL);
    
    css_calc_node *copy = css__calc_deep_copy(original);
    assert(copy != NULL);
    assert(copy->type == CSS_CALC_NODE_NUMBER);
    assert(copy->data.number == original->data.number);
    assert(copy != original);  /* Different memory location */
    
    css__calc_destroy(original);
    css__calc_destroy(copy);
    
    printf("  PASS: number node deep copied\n");
}

/**
 * Test 2: Deep copy of dimension node
 */
static void test_deep_copy_dimension(void)
{
    printf("TEST: test_deep_copy_dimension\n");
    
    css_calc_node *original = create_dimension_node(
        100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    assert(original != NULL);
    
    css_calc_node *copy = css__calc_deep_copy(original);
    assert(copy != NULL);
    assert(copy->type == CSS_CALC_NODE_DIMENSION);
    assert(copy->data.dimension.value == original->data.dimension.value);
    assert(copy->data.dimension.unit == original->data.dimension.unit);
    
    css__calc_destroy(original);
    css__calc_destroy(copy);
    
    printf("  PASS: dimension node deep copied\n");
}

/**
 * Test 3: Deep copy of operator node (tree)
 */
static void test_deep_copy_operator_tree(void)
{
    printf("TEST: test_deep_copy_operator_tree\n");
    
    /* Create: calc(100px + 50px) */
    css_calc_node *left = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *right = create_dimension_node(50 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *original = create_operator_node('+', left, right);
    
    assert(original != NULL);
    
    css_calc_node *copy = css__calc_deep_copy(original);
    assert(copy != NULL);
    assert(copy->type == CSS_CALC_NODE_OPERATOR);
    assert(copy->data.op.op == '+');
    assert(copy->data.op.left != NULL);
    assert(copy->data.op.right != NULL);
    
    /* Verify it's a deep copy (different memory) */
    assert(copy->data.op.left != original->data.op.left);
    assert(copy->data.op.right != original->data.op.right);
    
    /* Verify values - need to cast void* to css_calc_node* */
    css_calc_node *copy_left = (css_calc_node *)copy->data.op.left;
    css_calc_node *copy_right = (css_calc_node *)copy->data.op.right;
    assert(copy_left->data.dimension.value == 100 * (1 << CSS_RADIX_POINT));
    assert(copy_right->data.dimension.value == 50 * (1 << CSS_RADIX_POINT));
    
    css__calc_destroy(original);  /* This will destroy left and right too */
    css__calc_destroy(copy);      /* This will destroy copied left and right too */
    
    printf("  PASS: operator tree deep copied\n");
}

/**
 * Test 4: Equality comparison - identical nodes
 */
static void test_is_equal_identical(void)
{
    printf("TEST: test_is_equal_identical\n");
    
    css_calc_node *a = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *b = css__calc_deep_copy(a);
    
    assert(a != NULL);
    assert(b != NULL);
    
    bool equal = css__calc_is_equal(a, b);
    assert(equal == true);
    
    css__calc_destroy(a);
    css__calc_destroy(b);
    
    printf("  PASS: identical nodes are equal\n");
}

/**
 * Test 5: Equality comparison - different values
 */
static void test_is_equal_different_values(void)
{
    printf("TEST: test_is_equal_different_values\n");
    
    css_calc_node *a = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *b = create_dimension_node(200 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    
    bool equal = css__calc_is_equal(a, b);
    assert(equal == false);
    
    css__calc_destroy(a);
    css__calc_destroy(b);
    
    printf("  PASS: different values are not equal\n");
}

/**
 * Test 6: Equality comparison - different units
 */
static void test_is_equal_different_units(void)
{
    printf("TEST: test_is_equal_different_units\n");
    
    css_calc_node *a = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *b = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_EM);
    
    bool equal = css__calc_is_equal(a, b);
    assert(equal == false);
    
    css__calc_destroy(a);
    css__calc_destroy(b);
    
    printf("  PASS: different units are not equal\n");
}

/**
 * Test 7: Equality comparison - different operators
 */
static void test_is_equal_different_operators(void)
{
    printf("TEST: test_is_equal_different_operators\n");
    
    css_calc_node *left1 = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *right1 = create_dimension_node(50 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *a = create_operator_node('+', left1, right1);
    
    css_calc_node *left2 = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *right2 = create_dimension_node(50 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *b = create_operator_node('-', left2, right2);
    
    bool equal = css__calc_is_equal(a, b);
    assert(equal == false);
    
    css__calc_destroy(a);
    css__calc_destroy(b);
    
    printf("  PASS: different operators are not equal\n");
}

/**
 * Test 8: Equality comparison - complex trees
 */
static void test_is_equal_complex_trees(void)
{
    printf("TEST: test_is_equal_complex_trees\n");
    
    /* Create: calc(100px + 50px) */
    css_calc_node *left1 = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *right1 = create_dimension_node(50 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *a = create_operator_node('+', left1, right1);
    
    /* Create identical tree */
    css_calc_node *left2 = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *right2 = create_dimension_node(50 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *b = create_operator_node('+', left2, right2);
    
    bool equal = css__calc_is_equal(a, b);
    assert(equal == true);
    
    css__calc_destroy(a);
    css__calc_destroy(b);
    
    printf("  PASS: complex identical trees are equal\n");
}

/**
 * Test 9: NULL node handling
 */
static void test_null_handling(void)
{
    printf("TEST: test_null_handling\n");
    
    /* NULL == NULL should be true */
    bool equal1 = css__calc_is_equal(NULL, NULL);
    assert(equal1 == true);
    
    /* NULL != non-NULL */
    css_calc_node *node = create_number_node(100 * (1 << CSS_RADIX_POINT));
    bool equal2 = css__calc_is_equal(NULL, node);
    assert(equal2 == false);
    bool equal3 = css__calc_is_equal(node, NULL);
    assert(equal3 == false);
    
    css__calc_destroy(node);
    
    printf("  PASS: NULL handling correct\n");
}

/**
 * Test 10: Destroy NULL node
 */
static void test_destroy_null(void)
{
    printf("TEST: test_destroy_null\n");
    
    /* Should not crash */
    css_error err = css__calc_destroy(NULL);
    assert(err == CSS_OK);
    
    printf("  PASS: destroy NULL is safe\n");
}

/**
 * Test 11: Deep copy NULL node
 */
static void test_deep_copy_null(void)
{
    printf("TEST: test_deep_copy_null\n");
    
    css_calc_node *copy = css__calc_deep_copy(NULL);
    assert(copy == NULL);
    
    printf("  PASS: deep copy NULL returns NULL\n");
}

/**
 * Test 12: Memory leak test - destroy complex tree
 */
static void test_memory_leak_complex_tree(void)
{
    printf("TEST: test_memory_leak_complex_tree\n");
    
    /* Create complex tree: calc((100px + 50px) * 2) */
    css_calc_node *left_inner = create_dimension_node(100 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *right_inner = create_dimension_node(50 * (1 << CSS_RADIX_POINT), CSS_UNIT_PX);
    css_calc_node *inner_op = create_operator_node('+', left_inner, right_inner);
    
    css_calc_node *multiplier = create_number_node(2 * (1 << CSS_RADIX_POINT));
    css_calc_node *root = create_operator_node('*', inner_op, multiplier);
    
    /* Destroy should free all nodes */
    css_error err = css__calc_destroy(root);
    assert(err == CSS_OK);
    
    printf("  PASS: complex tree destroyed without leaks\n");
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    UNUSED(argc);
    UNUSED(argv);
    
    printf("Starting calc() tree operation tests...\n\n");
    
    test_deep_copy_number();
    test_deep_copy_dimension();
    test_deep_copy_operator_tree();
    test_is_equal_identical();
    test_is_equal_different_values();
    test_is_equal_different_units();
    test_is_equal_different_operators();
    test_is_equal_complex_trees();
    test_null_handling();
    test_destroy_null();
    test_deep_copy_null();
    test_memory_leak_complex_tree();
    
    printf("\nAll calc() tree operation tests passed!\n");
    
    return 0;
}

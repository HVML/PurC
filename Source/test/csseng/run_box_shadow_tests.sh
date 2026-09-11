#!/bin/bash
# Box-Shadow Test Runner Script
# Tests CSS3.0 box-shadow property parsing, cascading, and computed values

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/../../../build"
TEST_DATA_DIR="${SCRIPT_DIR}/data/css"
SELECT_DATA_DIR="${SCRIPT_DIR}/data/select"

echo "========================================"
echo "CSS3.0 Box-Shadow Test Suite"
echo "========================================"
echo ""

# Check if build directory exists
if [ ! -d "${BUILD_DIR}" ]; then
    echo "Error: Build directory not found: ${BUILD_DIR}"
    echo "Please run cmake and make first."
    exit 1
fi

cd "${BUILD_DIR}"

# Compile if needed
echo "Step 1: Compiling box-shadow test..."
if [ ! -f "Source/test/csseng/box_shadow" ]; then
    make -j$(nproc) box_shadow || {
        echo "Compilation failed!"
        exit 1
    }
fi
echo "✓ Compilation successful"
echo ""

# Run parsing tests
echo "Step 2: Running box-shadow parsing tests..."
echo "----------------------------------------"
TEST_FILE="${TEST_DATA_DIR}/box-shadow.css"
if [ -f "${TEST_FILE}" ]; then
    echo "Testing: ${TEST_FILE}"
    Source/test/csseng/box_shadow "${TEST_FILE}"
    echo "✓ Parsing test passed"
else
    echo "Error: Test file not found: ${TEST_FILE}"
    exit 1
fi
echo ""

# Run cascade tests
echo "Step 3: Running box-shadow cascade tests..."
echo "----------------------------------------"
SELECT_TEST_FILE="${SELECT_DATA_DIR}/box-shadow.css"
if [ -f "${SELECT_TEST_FILE}" ]; then
    echo "Testing: ${SELECT_TEST_FILE}"
    Source/test/csseng/select "${SELECT_TEST_FILE}"
    echo "✓ Cascade test passed"
else
    echo "Error: Select test file not found: ${SELECT_TEST_FILE}"
    exit 1
fi
echo ""

echo "========================================"
echo "All Box-Shadow Tests Passed!"
echo "========================================"

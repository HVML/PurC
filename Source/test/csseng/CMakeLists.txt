include(PurCCommon)

enable_testing()

# csdetect
PURC_EXECUTABLE_DECLARE(csdetect)

list(APPEND csdetect_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND csdetect_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND csdetect_SOURCES
    csdetect.c
)

set(csdetect_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(csdetect)
PURC_COMPUTE_SOURCES(csdetect)

# lexauto
PURC_EXECUTABLE_DECLARE(lexauto)

list(APPEND lexauto_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND lexauto_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND lexauto_SOURCES
    lexauto.c
)

set(lexauto_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(lexauto)
PURC_COMPUTE_SOURCES(lexauto)

# number
PURC_EXECUTABLE_DECLARE(number)

list(APPEND number_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND number_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND number_SOURCES
    number.c
)

set(number_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(number)
PURC_COMPUTE_SOURCES(number)

# parseauto
PURC_EXECUTABLE_DECLARE(parseauto)

list(APPEND parseauto_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND parseauto_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND parseauto_SOURCES
    parseauto.c
)

set(parseauto_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(parseauto)
PURC_COMPUTE_SOURCES(parseauto)

# parse2auto
PURC_EXECUTABLE_DECLARE(parse2auto)

list(APPEND parse2auto_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND parse2auto_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND parse2auto_SOURCES
    parse2auto.c
)

set(parse2auto_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(parse2auto)
PURC_COMPUTE_SOURCES(parse2auto)

# select
PURC_EXECUTABLE_DECLARE(select)

list(APPEND select_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND select_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND select_SOURCES
    select.c
)

set(select_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(select)
PURC_COMPUTE_SOURCES(select)

if (LIBCHECK_FOUND)
    add_subdirectory(wapcaplet)
endif ()

add_subdirectory(parserutils)


# box_shadow - CSS3 box-shadow parsing test
PURC_EXECUTABLE_DECLARE(box_shadow)

list(APPEND box_shadow_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND box_shadow_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND box_shadow_SOURCES
    box_shadow.c
)

set(box_shadow_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(box_shadow)
PURC_COMPUTE_SOURCES(box_shadow)

# test_box_shadow - CSS3 box-shadow unit tests with assertions
PURC_EXECUTABLE_DECLARE(test_box_shadow)

list(APPEND test_box_shadow_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_box_shadow_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_box_shadow_SOURCES
    test_box_shadow.c
)

set(test_box_shadow_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_box_shadow)
PURC_COMPUTE_SOURCES(test_box_shadow)

# test_gradient - CSS3 gradient parsing and computed style unit tests
PURC_EXECUTABLE_DECLARE(test_gradient)

list(APPEND test_gradient_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_gradient_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_gradient_SOURCES
    test_gradient.c
)

set(test_gradient_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_gradient)
PURC_COMPUTE_SOURCES(test_gradient)

# test_css_variable - CSS3 custom properties (CSS variables) unit tests
PURC_EXECUTABLE_DECLARE(test_css_variable)

list(APPEND test_css_variable_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_css_variable_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_css_variable_SOURCES
    test_css_variable.c
)

set(test_css_variable_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_css_variable)
PURC_COMPUTE_SOURCES(test_css_variable)

# test_background_border_image - computed/background/border-image unit tests
PURC_EXECUTABLE_DECLARE(test_background_border_image)

list(APPEND test_background_border_image_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_background_border_image_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_background_border_image_SOURCES
    test_background_border_image.c
)

set(test_background_border_image_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_background_border_image)
PURC_COMPUTE_SOURCES(test_background_border_image)

# test_calc_parse - calc() parsing unit tests
PURC_EXECUTABLE_DECLARE(test_calc_parse)

list(APPEND test_calc_parse_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_calc_parse_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_parse_SOURCES
    test_calc_parse.c
)

set(test_calc_parse_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_parse)
PURC_COMPUTE_SOURCES(test_calc_parse)

# test_calc_evaluate - calc() evaluation unit tests
PURC_EXECUTABLE_DECLARE(test_calc_evaluate)

list(APPEND test_calc_evaluate_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_calc_evaluate_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_evaluate_SOURCES
    test_calc_evaluate.c
)

set(test_calc_evaluate_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_evaluate)
PURC_COMPUTE_SOURCES(test_calc_evaluate)

# test_calc_tree_ops - calc() tree operation tests
PURC_EXECUTABLE_DECLARE(test_calc_tree_ops)

list(APPEND test_calc_tree_ops_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_calc_tree_ops_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_tree_ops_SOURCES
    test_calc_tree_ops.c
)

set(test_calc_tree_ops_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_tree_ops)
PURC_COMPUTE_SOURCES(test_calc_tree_ops)

# test_calc_cascade - calc() cascade and composition tests
PURC_EXECUTABLE_DECLARE(test_calc_cascade)

list(APPEND test_calc_cascade_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_calc_cascade_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_cascade_SOURCES
    test_calc_cascade.c
)

set(test_calc_cascade_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_cascade)
PURC_COMPUTE_SOURCES(test_calc_cascade)

# test_calc_integration - calc() integration tests
PURC_EXECUTABLE_DECLARE(test_calc_integration)

list(APPEND test_calc_integration_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_calc_integration_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_integration_SOURCES
    test_calc_integration.c
)

set(test_calc_integration_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_integration)
PURC_COMPUTE_SOURCES(test_calc_integration)

# test_calc_performance - calc() performance tests
PURC_EXECUTABLE_DECLARE(test_calc_performance)

list(APPEND test_calc_performance_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
)

list(APPEND test_calc_performance_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_performance_SOURCES
    test_calc_performance.c
)

set(test_calc_performance_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_performance)
PURC_COMPUTE_SOURCES(test_calc_performance)

# test_calc_xgui_flow - end-to-end calc() invocation flow used by xGUI/foil
PURC_EXECUTABLE_DECLARE(test_calc_xgui_flow)

list(APPEND test_calc_xgui_flow_PRIVATE_INCLUDE_DIRECTORIES
    "${CSSENG_DIR}/include"
    "${CSSENG_DIR}"
    "${CSSEng_DERIVED_SOURCES_DIR}"
)

list(APPEND test_calc_xgui_flow_SYSTEM_INCLUDE_DIRECTORIES
    "${FORWARDING_HEADERS_DIR}/csseng"
)

list(APPEND test_calc_xgui_flow_SOURCES
    test_calc_xgui_flow.c
)

set(test_calc_xgui_flow_LIBRARIES
    PurC::CSSEng
)

PURC_EXECUTABLE(test_calc_xgui_flow)
PURC_COMPUTE_SOURCES(test_calc_xgui_flow)

# These executables use assert() as their test oracle. Keep checks enabled in
# release-like CI configurations that define NDEBUG.
set(CSSENG_ASSERT_TEST_TARGETS
    csdetect lexauto number parseauto parse2auto select box_shadow
    test_box_shadow test_gradient test_css_variable
    test_background_border_image test_calc_parse test_calc_evaluate
    test_calc_tree_ops test_calc_cascade test_calc_integration
    test_calc_performance test_calc_xgui_flow)
if (MSVC)
    set(CSSENG_UNDEBUG_OPTION /UNDEBUG)
else ()
    set(CSSENG_UNDEBUG_OPTION -UNDEBUG)
endif ()
foreach (test_target IN LISTS CSSENG_ASSERT_TEST_TARGETS)
    target_compile_options(${test_target} PRIVATE ${CSSENG_UNDEBUG_OPTION})
endforeach ()

add_test(NAME csseng_xgui_calc_flow
    COMMAND test_calc_xgui_flow)

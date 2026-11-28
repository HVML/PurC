cmake_minimum_required(VERSION 3.15)

# csspropgen is a build-time HOST tool: it is run on the build machine to
# generate the CSS property parser sources (see CSSEng/CMakeLists.txt). When
# cross-compiling it must be built with the HOST compiler, not the cross
# compiler, otherwise the resulting binary cannot execute on the build host
# ("Exec format error").
if (CMAKE_HOST_UNIX)
    find_program(HOST_CC_FOUND cc)
    if (NOT HOST_CC_FOUND)
        find_program(HOST_CC_FOUND gcc)
    endif ()
elseif (CMAKE_HOST_WIN32)
    find_program(HOST_CC_FOUND cl)
endif ()

if (NOT HOST_CC_FOUND)
    message(FATAL_ERROR "Could NOT find host C compiler")
endif ()

# This is the path CSSEng/CMakeLists.txt invokes at build time.
set(CSSPROPGEN_BIN "${CMAKE_CURRENT_BINARY_DIR}/csspropgen")

message(STATUS "Building host tool csspropgen with ${HOST_CC_FOUND}")

# Compile natively at configure time with a clean command line (no cross
# toolchain flags or sysroot include dirs).
execute_process(
    COMMAND ${HOST_CC_FOUND} -O2 -o "${CSSPROPGEN_BIN}"
            "${CMAKE_CURRENT_SOURCE_DIR}/css_property_parser_gen.c"
    RESULT_VARIABLE _csspropgen_rc
    OUTPUT_VARIABLE _csspropgen_out
    ERROR_VARIABLE _csspropgen_err
)
if (_csspropgen_rc)
    message(FATAL_ERROR "Failed to build native csspropgen with ${HOST_CC_FOUND}:\n${_csspropgen_err}")
endif ()

# Provide a `csspropgen` target so add_dependencies(CSSEng csspropgen) keeps
# working; the real binary is already produced above at configure time.
# Do not list the binary in DEPENDS: with the Ninja generator the file shares
# its name with this target, which makes CMake create a self-dependency cycle.
add_custom_target(csspropgen)

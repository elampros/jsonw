# jsonw - header-only C++11 wrapper around json-c.
#
# Minimum 3.5 on purpose: it is the oldest version CMake 4.x still accepts, and
# it works with the cmake3 package on CentOS 7. The stock CentOS 7 "cmake" is
# 2.8.12 and is too old - use cmake3 there.
cmake_minimum_required(VERSION 3.5)

project(jsonw VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)        # plain C++11, no GNU extensions

option(JSONW_BUILD_TESTS    "Build the jsonw test suite" ON)
option(JSONW_BUILD_EXAMPLES "Build the jsonw examples"   ON)
option(JSONW_WERROR         "Turn compiler warnings into errors" OFF)

# ---------------------------------------------------------------------------
# find json-c
# ---------------------------------------------------------------------------

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND OR PKG_CONFIG_FOUND)
    pkg_check_modules(JSONC QUIET json-c)
endif()

if(JSONC_FOUND)
    set(JSONW_JSONC_INCLUDE_DIRS ${JSONC_INCLUDE_DIRS})
    set(JSONW_JSONC_LIBRARIES    ${JSONC_LIBRARIES})
    set(JSONW_JSONC_LIBRARY_DIRS ${JSONC_LIBRARY_DIRS})
    set(JSONW_JSONC_VERSION      "${JSONC_VERSION}")

    # json-c reports an include dir that points *inside* json-c/ (0.11 uses
    # "-I${includedir}/json-c"). We include our headers as <json-c/json.h>, so
    # the parent directory has to be on the include path as well.
    foreach(_dir ${JSONC_INCLUDE_DIRS})
        get_filename_component(_leaf "${_dir}" NAME)
        if(_leaf STREQUAL "json-c")
            get_filename_component(_parent "${_dir}" DIRECTORY)
            if(_parent)
                list(APPEND JSONW_JSONC_INCLUDE_DIRS "${_parent}")
            endif()
        endif()
    endforeach()
else()
    # No pkg-config, or no .pc file: look for the header and the library directly.
    find_path(JSONW_JSONC_INCLUDE_DIR json-c/json.h)
    find_library(JSONW_JSONC_LIBRARY NAMES json-c json)
    if(NOT JSONW_JSONC_INCLUDE_DIR OR NOT JSONW_JSONC_LIBRARY)
        message(FATAL_ERROR
            "json-c was not found.\n"
            "  Debian/Ubuntu: sudo apt install libjson-c-dev\n"
            "  CentOS/RHEL:   sudo yum install json-c-devel\n"
            "Or point CMake at it with -DCMAKE_PREFIX_PATH=/path/to/json-c")
    endif()
    set(JSONW_JSONC_INCLUDE_DIRS ${JSONW_JSONC_INCLUDE_DIR})
    set(JSONW_JSONC_LIBRARIES    ${JSONW_JSONC_LIBRARY})
    set(JSONW_JSONC_VERSION      "unknown (found without pkg-config)")
endif()

if(JSONW_JSONC_INCLUDE_DIRS)
    list(REMOVE_DUPLICATES JSONW_JSONC_INCLUDE_DIRS)
endif()

message(STATUS "jsonw: json-c version ${JSONW_JSONC_VERSION}")
message(STATUS "jsonw: json-c includes ${JSONW_JSONC_INCLUDE_DIRS}")

# ---------------------------------------------------------------------------
# the library itself: headers only, nothing to compile
# ---------------------------------------------------------------------------

add_library(jsonw INTERFACE)
target_include_directories(jsonw INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    ${JSONW_JSONC_INCLUDE_DIRS})
target_link_libraries(jsonw INTERFACE ${JSONW_JSONC_LIBRARIES})
if(JSONW_JSONC_LIBRARY_DIRS)
    link_directories(${JSONW_JSONC_LIBRARY_DIRS})
endif()

# Warning flags are applied to our own targets, not exported to users of the
# library, who may well build with different settings.
set(JSONW_WARNINGS -Wall -Wextra -pedantic)
if(JSONW_WERROR)
    list(APPEND JSONW_WARNINGS -Werror)
endif()

# ---------------------------------------------------------------------------
# tests
# ---------------------------------------------------------------------------

if(JSONW_BUILD_TESTS)
    enable_testing()
    add_executable(test_json_value tests/test_json_value.cpp)
    target_link_libraries(test_json_value PRIVATE jsonw)
    target_include_directories(test_json_value PRIVATE tests)
    target_compile_options(test_json_value PRIVATE ${JSONW_WARNINGS})
    add_test(NAME json_value COMMAND test_json_value)
endif()

# ---------------------------------------------------------------------------
# examples
# ---------------------------------------------------------------------------

if(JSONW_BUILD_EXAMPLES)
    add_executable(demo examples/demo.cpp)
    target_link_libraries(demo PRIVATE jsonw)
    target_compile_options(demo PRIVATE ${JSONW_WARNINGS})
endif()

# ---------------------------------------------------------------------------
# installing: copy the headers, nothing else
# ---------------------------------------------------------------------------

include(GNUInstallDirs)
install(DIRECTORY include/jsonw DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

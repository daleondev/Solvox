cmake_minimum_required(VERSION 3.25)

project(solvox LANGUAGES C CXX)

if(SVX_BUILD_TESTS)
    enable_testing()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(SolvoxCompilerWarnings)

set(_svx_targets
    "motion"
    "scanner"
    "client"
    "simulation"
)
set(_svx_motion_platforms "stm32" "desktop")
set(_svx_scanner_platforms "jetson" "desktop")

if(NOT SVX_TARGET IN_LIST _svx_targets)
    message(FATAL_ERROR "Invalid SVX_TARGET='${SVX_TARGET}'")
endif()

if(SVX_TARGET STREQUAL "motion" AND NOT SVX_MOTION_PLATFORM IN_LIST _svx_motion_platforms)
    message(FATAL_ERROR "Invalid SVX_MOTION_PLATFORM='${SVX_MOTION_PLATFORM}'")
endif()

if(SVX_TARGET STREQUAL "scanner" AND NOT SVX_SCANNER_PLATFORM IN_LIST _svx_scanner_platforms)
    message(FATAL_ERROR "Invalid SVX_SCANNER_PLATFORM='${SVX_SCANNER_PLATFORM}'")
endif()

if(SVX_BUILD_CLANG_TIDY_PLUGIN)
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "SVX_BUILD_CLANG_TIDY_PLUGIN is only supported in host builds")
    endif()

    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/clang-tidy/CMakeLists.txt")
        message(FATAL_ERROR "SVX_BUILD_CLANG_TIDY_PLUGIN requires tools/clang-tidy/CMakeLists.txt")
    endif()
    add_subdirectory(tools/clang-tidy)
endif()

add_subdirectory(src)

cmake_minimum_required(VERSION 3.25)

project(solvox LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(SolvoxCompilerWarnings)

set(_svx_targets
    "tools"
    "motion"
    "scanner"
    "cuda-core"
    "client"
    "simulation"
)
set(_svx_motion_platforms "stm32" "desktop")
set(_svx_scanner_platforms "jetson" "desktop")
set(_svx_cuda_backends "cuda")

option(SVX_ALLOW_HOST_ARCH_CUDA_COMPILE_CHECK
       "Allow the CUDA 10.2 Tier 2 syntax-only compile check on a non-aarch64 host" OFF
)

if(NOT SVX_TARGET IN_LIST _svx_targets)
    message(FATAL_ERROR "Invalid SVX_TARGET='${SVX_TARGET}'")
endif()

if(SVX_BUILD_TESTS)
    enable_testing()
endif()

if(SVX_TARGET STREQUAL "motion")
    if(NOT SVX_MOTION_PLATFORM IN_LIST _svx_motion_platforms)
        message(FATAL_ERROR "Invalid SVX_MOTION_PLATFORM='${SVX_MOTION_PLATFORM}'")
    endif()
elseif(DEFINED SVX_MOTION_PLATFORM AND NOT SVX_MOTION_PLATFORM STREQUAL "")
    message(FATAL_ERROR "SVX_MOTION_PLATFORM is only valid when SVX_TARGET=motion")
endif()

if(SVX_TARGET STREQUAL "scanner")
    if(NOT SVX_SCANNER_PLATFORM IN_LIST _svx_scanner_platforms)
        message(FATAL_ERROR "Invalid SVX_SCANNER_PLATFORM='${SVX_SCANNER_PLATFORM}'")
    endif()
elseif(DEFINED SVX_SCANNER_PLATFORM AND NOT SVX_SCANNER_PLATFORM STREQUAL "")
    message(FATAL_ERROR "SVX_SCANNER_PLATFORM is only valid when SVX_TARGET=scanner")
endif()

if(SVX_TARGET STREQUAL "cuda-core")
    if(NOT SVX_CUDA_BACKEND IN_LIST _svx_cuda_backends)
        message(FATAL_ERROR "cuda-core requires SVX_CUDA_BACKEND=cuda")
    endif()
    enable_language(CUDA)
    set(_svx_cuda_version "${CMAKE_CUDA_COMPILER_VERSION}")

    if(_svx_cuda_version VERSION_LESS 10.2 OR _svx_cuda_version VERSION_GREATER_EQUAL 13.0)
        message(FATAL_ERROR "CUDA 10.2 or 11.8-12.x is required")
    endif()

    if(_svx_cuda_version VERSION_LESS 10.3)
        if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
           OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 8
           OR CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 9
        )
            message(FATAL_ERROR "CUDA 10.2 requires GCC 8")
        endif()
        if(NOT CMAKE_CUDA_ARCHITECTURES STREQUAL "53")
            message(FATAL_ERROR "CUDA 10.2 requires CMAKE_CUDA_ARCHITECTURES=53")
        endif()
        string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _svx_cuda_system_processor)
        if(NOT _svx_cuda_system_processor MATCHES "^(aarch64|arm64)$"
           AND NOT SVX_ALLOW_HOST_ARCH_CUDA_COMPILE_CHECK
        )
            message(
                FATAL_ERROR
                    "CUDA 10.2 production archives require CMAKE_SYSTEM_PROCESSOR=aarch64 or arm64; "
                    "Tier 2 host compile checks must explicitly set "
                    "SVX_ALLOW_HOST_ARCH_CUDA_COMPILE_CHECK=ON"
            )
        endif()
    elseif(_svx_cuda_version VERSION_LESS 11.8)
        message(FATAL_ERROR "Desktop CUDA builds require CUDA 11.8-12.x")
    elseif(NOT CMAKE_CUDA_ARCHITECTURES STREQUAL "53-virtual")
        message(FATAL_ERROR "CUDA 11.8-12.x requires CMAKE_CUDA_ARCHITECTURES=53-virtual")
    endif()

    if(NOT CMAKE_CUDA_STANDARD EQUAL 14 OR CMAKE_CUDA_EXTENSIONS)
        message(FATAL_ERROR "CUDA requires C++14 with extensions disabled")
    endif()

elseif(DEFINED SVX_CUDA_BACKEND AND NOT SVX_CUDA_BACKEND STREQUAL "")
    message(FATAL_ERROR "SVX_CUDA_BACKEND is only valid when SVX_TARGET=cuda-core")
endif()

if(NOT SVX_TARGET STREQUAL "client" AND SVX_BUILD_DESKTOP_QT)
    message(FATAL_ERROR "SVX_BUILD_DESKTOP_QT is only valid when SVX_TARGET=client")
endif()

if(SVX_BUILD_CLANG_TIDY_PLUGIN AND CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "SVX_BUILD_CLANG_TIDY_PLUGIN is only supported in host builds")
endif()

if(SVX_TARGET STREQUAL "tools")
    if(NOT SVX_BUILD_CLANG_TIDY_PLUGIN)
        message(FATAL_ERROR "The tools target requires SVX_BUILD_CLANG_TIDY_PLUGIN=ON")
    endif()
    add_subdirectory(tools/clang-tidy)
else()
    add_subdirectory(src)
endif()

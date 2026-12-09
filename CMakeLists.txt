cmake_minimum_required(VERSION 3.25)

project(solvox LANGUAGES C CXX)
enable_testing()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(SolvoxCompilerWarnings)

set(SVX_TARGET_GROUP
    ""
    CACHE STRING "Solvox build target group"
)
set(SVX_STM32_PLATFORM
    "stm32"
    CACHE STRING "STM32 HAL platform"
)
set(SVX_SCANNER_PLATFORM
    "jetson"
    CACHE STRING "Scanner application platform"
)
set(SVX_CUDA_BACKEND
    "cpu_ref"
    CACHE STRING "CUDA core backend"
)
set(SVX_BUILD_DESKTOP_QT
    OFF
    CACHE BOOL "Build the Qt desktop frontend"
)
set(SVX_BUILD_CLANG_TIDY_PLUGIN
    OFF
    CACHE BOOL "Build the custom clang-tidy plugin"
)
set(SVX_SIM_GUI
    OFF
    CACHE BOOL "Build the simulator GUI"
)
set(SVX_QT6_PREFIX
    ""
    CACHE PATH "Optional Qt 6 prefix"
)

set(_svx_target_groups
    "desktop"
    "desktop-host-test"
    "jetson-cuda-build"
    "jetson-cuda-sim"
    "jetson-host-test"
    "sil"
    "sim-gui"
    "sim-host-test"
    "stm32"
    "stm32-host-test"
    "stm32-sim"
)
set(_svx_stm32_platforms "stm32" "sim")
set(_svx_scanner_platforms "jetson" "sim")
set(_svx_cuda_backends "cpu_ref" "cuda")

if(NOT SVX_TARGET_GROUP IN_LIST _svx_target_groups)
    message(FATAL_ERROR "Invalid SVX_TARGET_GROUP='${SVX_TARGET_GROUP}'")
endif()

if(NOT SVX_STM32_PLATFORM IN_LIST _svx_stm32_platforms)
    message(FATAL_ERROR "Invalid SVX_STM32_PLATFORM='${SVX_STM32_PLATFORM}'")
endif()

if(NOT SVX_SCANNER_PLATFORM IN_LIST _svx_scanner_platforms)
    message(FATAL_ERROR "Invalid SVX_SCANNER_PLATFORM='${SVX_SCANNER_PLATFORM}'")
endif()

if(NOT SVX_CUDA_BACKEND IN_LIST _svx_cuda_backends)
    message(FATAL_ERROR "Invalid SVX_CUDA_BACKEND='${SVX_CUDA_BACKEND}'")
endif()

if(SVX_TARGET_GROUP STREQUAL "stm32" AND NOT SVX_STM32_PLATFORM STREQUAL "stm32")
    message(FATAL_ERROR "stm32 requires SVX_STM32_PLATFORM=stm32")
endif()

if((SVX_TARGET_GROUP STREQUAL "stm32-sim" OR SVX_TARGET_GROUP STREQUAL "sil") AND NOT SVX_STM32_PLATFORM
                                                                                  STREQUAL "sim"
)
    message(FATAL_ERROR "${SVX_TARGET_GROUP} requires SVX_STM32_PLATFORM=sim")
endif()

if((SVX_TARGET_GROUP STREQUAL "jetson-cuda-build" OR SVX_TARGET_GROUP STREQUAL "jetson-cuda-sim")
   AND NOT SVX_CUDA_BACKEND STREQUAL "cuda"
)
    message(FATAL_ERROR "${SVX_TARGET_GROUP} requires SVX_CUDA_BACKEND=cuda")
endif()

if((SVX_TARGET_GROUP STREQUAL "sil" OR SVX_TARGET_GROUP STREQUAL "jetson-cuda-sim")
   AND NOT SVX_SCANNER_PLATFORM STREQUAL "sim"
)
    message(FATAL_ERROR "${SVX_TARGET_GROUP} requires SVX_SCANNER_PLATFORM=sim")
endif()

if(SVX_CUDA_BACKEND STREQUAL "cuda" AND NOT (SVX_TARGET_GROUP STREQUAL "jetson-cuda-build"
                                             OR SVX_TARGET_GROUP STREQUAL "jetson-cuda-sim")
)
    message(FATAL_ERROR "SVX_CUDA_BACKEND=cuda is only valid for jetson-cuda-build or jetson-cuda-sim")
endif()

if(SVX_SIM_GUI AND NOT SVX_TARGET_GROUP STREQUAL "sim-gui")
    message(FATAL_ERROR "SVX_SIM_GUI is only valid for the sim-gui target group")
endif()

if(SVX_SCANNER_PLATFORM STREQUAL "sim" AND NOT (SVX_TARGET_GROUP STREQUAL "sil" OR SVX_TARGET_GROUP STREQUAL
                                                                                   "jetson-cuda-sim")
)
    message(FATAL_ERROR "SVX_SCANNER_PLATFORM=sim is only valid for the sil or jetson-cuda-sim target group")
endif()

if(SVX_CUDA_BACKEND STREQUAL "cuda")
    enable_language(CUDA)

    if(SVX_TARGET_GROUP STREQUAL "jetson-cuda-build")
        if(CMAKE_CUDA_COMPILER_VERSION VERSION_LESS "10.2" OR CMAKE_CUDA_COMPILER_VERSION
                                                              VERSION_GREATER_EQUAL "10.3"
        )
            message(FATAL_ERROR "jetson-cuda-build requires CUDA 10.2")
        endif()
        if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
           OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS "8.0"
           OR CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL "9.0"
        )
            message(FATAL_ERROR "jetson-cuda-build requires GCC 8 as the CUDA host compiler")
        endif()
    elseif(SVX_TARGET_GROUP STREQUAL "jetson-cuda-sim"
           AND (CMAKE_CUDA_COMPILER_VERSION VERSION_LESS "11.8" OR CMAKE_CUDA_COMPILER_VERSION
                                                                   VERSION_GREATER_EQUAL "13.0")
    )
        message(
            FATAL_ERROR "jetson-cuda-sim requires CUDA 11.8-12.x; Maxwell sm_53 is unavailable in CUDA >= 13"
        )
    endif()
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

if(SVX_BUILD_DESKTOP_QT AND NOT SVX_TARGET_GROUP STREQUAL "desktop")
    message(FATAL_ERROR "SVX_BUILD_DESKTOP_QT is only valid for the desktop target group")
endif()

if(SVX_TARGET_GROUP STREQUAL "stm32"
   OR SVX_TARGET_GROUP STREQUAL "stm32-host-test"
   OR SVX_TARGET_GROUP STREQUAL "stm32-sim"
)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/shared/protocol/CMakeLists.txt")
        add_subdirectory(firmware/shared/protocol)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/sim_api/CMakeLists.txt" AND SVX_STM32_PLATFORM STREQUAL
                                                                              "sim"
    )
        add_subdirectory(shared/sim_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/stm32/CMakeLists.txt")
        add_subdirectory(firmware/stm32)
    endif()
elseif(SVX_TARGET_GROUP STREQUAL "jetson-cuda-build")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/jetson/cuda_core/CMakeLists.txt")
        add_subdirectory(firmware/jetson/cuda_core)
    endif()
elseif(SVX_TARGET_GROUP STREQUAL "jetson-host-test" OR SVX_TARGET_GROUP STREQUAL "jetson-cuda-sim")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/shared/protocol/CMakeLists.txt")
        add_subdirectory(firmware/shared/protocol)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/desktop_api/CMakeLists.txt")
        add_subdirectory(shared/desktop_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/sim_api/CMakeLists.txt" AND SVX_SCANNER_PLATFORM STREQUAL
                                                                              "sim"
    )
        add_subdirectory(shared/sim_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/jetson/CMakeLists.txt")
        add_subdirectory(firmware/jetson)
    endif()
elseif(SVX_TARGET_GROUP STREQUAL "sim-host-test" OR SVX_TARGET_GROUP STREQUAL "sim-gui")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/desktop_api/CMakeLists.txt")
        add_subdirectory(shared/desktop_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/sim_api/CMakeLists.txt")
        add_subdirectory(shared/sim_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sim/CMakeLists.txt")
        add_subdirectory(sim)
    endif()
elseif(SVX_TARGET_GROUP STREQUAL "sil")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/shared/protocol/CMakeLists.txt")
        add_subdirectory(firmware/shared/protocol)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/desktop_api/CMakeLists.txt")
        add_subdirectory(shared/desktop_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/sim_api/CMakeLists.txt")
        add_subdirectory(shared/sim_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/stm32/CMakeLists.txt")
        add_subdirectory(firmware/stm32)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/firmware/jetson/CMakeLists.txt")
        add_subdirectory(firmware/jetson)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sim/CMakeLists.txt")
        add_subdirectory(sim)
    endif()
elseif(SVX_TARGET_GROUP STREQUAL "desktop-host-test" OR SVX_TARGET_GROUP STREQUAL "desktop")
    if(SVX_BUILD_DESKTOP_QT AND SVX_QT6_PREFIX)
        list(APPEND CMAKE_PREFIX_PATH "${SVX_QT6_PREFIX}")
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/desktop_api/CMakeLists.txt")
        add_subdirectory(shared/desktop_api)
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/apps/desktop_client/CMakeLists.txt")
        add_subdirectory(apps/desktop_client)
    endif()
endif()

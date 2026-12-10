if(SVX_SCANNER_PLATFORM STREQUAL "desktop")
    add_subdirectory(cuda_core)

    set(_svx_cuda_core_targets svx_cuda_core_cpuref svx_cuda_core_api_c11_check)
elseif(SVX_SCANNER_PLATFORM STREQUAL "jetson")
    if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
        message(FATAL_ERROR "scanner-jetson requires CMAKE_SYSTEM_PROCESSOR=aarch64")
    endif()
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 11)
        message(FATAL_ERROR "scanner-jetson requires GCC 11 or newer")
    endif()

    set(SVX_PREBUILT_CUDA_CORE_DIR
        ""
        CACHE PATH "Directory containing the prebuilt Jetson cuda_core library"
    )
    if(NOT SVX_PREBUILT_CUDA_CORE_DIR)
        message(FATAL_ERROR "scanner-jetson requires SVX_PREBUILT_CUDA_CORE_DIR")
    endif()

    set(_svx_cuda_core_include_dir "${SVX_PREBUILT_CUDA_CORE_DIR}/include")
    set(_svx_cuda_core_archive "${SVX_PREBUILT_CUDA_CORE_DIR}/lib/libsvx_cuda_core.a")
    if(NOT IS_DIRECTORY "${_svx_cuda_core_include_dir}")
        message(FATAL_ERROR "Prebuilt cuda_core include directory is missing: ${_svx_cuda_core_include_dir}")
    endif()
    if(NOT EXISTS "${_svx_cuda_core_archive}")
        message(FATAL_ERROR "Prebuilt cuda_core archive is missing: ${_svx_cuda_core_archive}")
    endif()

    add_library(svx_cuda_core STATIC IMPORTED GLOBAL)
    set_target_properties(
        svx_cuda_core PROPERTIES IMPORTED_LOCATION "${_svx_cuda_core_archive}"
                                 INTERFACE_INCLUDE_DIRECTORIES "${_svx_cuda_core_include_dir}"
    )
    set(_svx_cuda_core_targets svx_cuda_core)
endif()

add_library(svx_scanner_app STATIC scanner_smoke.cpp)
target_include_directories(
    svx_scanner_app
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(
    svx_scanner_app
    PUBLIC svx::api::client svx::firmware::protocol ${_svx_cuda_core_targets}
)
svx_apply_host_cxx20_flags(svx_scanner_app)

if(SVX_SCANNER_PLATFORM STREQUAL "jetson")
    target_sources(svx_scanner_app PRIVATE platform/jetson/platform_jetson_stub.cpp)
else()
    target_sources(svx_scanner_app PRIVATE platform/desktop/platform_desktop_stub.cpp)
    target_link_libraries(svx_scanner_app PRIVATE svx::api::simulation)
endif()

add_executable(svx_firmware_scanner main.cpp)
target_link_libraries(
    svx_firmware_scanner
    PRIVATE svx_scanner_app
)
svx_apply_host_cxx20_flags(svx_firmware_scanner)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

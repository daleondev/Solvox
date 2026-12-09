set(_svx_scanner_sources src/scanner_smoke.cpp)

if(SVX_SCANNER_PLATFORM STREQUAL "jetson")
    list(APPEND _svx_scanner_sources src/platform/jetson/platform_jetson_stub.cpp)
elseif(SVX_SCANNER_PLATFORM STREQUAL "sim")
    list(APPEND _svx_scanner_sources src/platform/sim/platform_sim_stub.cpp)
else()
    message(FATAL_ERROR "Unsupported SVX_SCANNER_PLATFORM='${SVX_SCANNER_PLATFORM}'")
endif()

add_library(svx_scanner_app STATIC ${_svx_scanner_sources})

svx_apply_host_cxx20_flags(svx_scanner_app)

target_include_directories(svx_scanner_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(svx_scanner_app PUBLIC svx_cuda_core_cpuref svx_desktop_api svx_protocol)

if(SVX_SCANNER_PLATFORM STREQUAL "sim")
    target_link_libraries(svx_scanner_app PUBLIC svx_sim_api)
endif()

add_library(svx_api_simulation INTERFACE)
add_library(svx::api::simulation ALIAS svx_api_simulation)

target_sources(
    svx_api_simulation
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include/sim_api_placeholder.hpp"
)
target_compile_features(
    svx_api_simulation
    INTERFACE cxx_std_20
)
target_include_directories(
    svx_api_simulation
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

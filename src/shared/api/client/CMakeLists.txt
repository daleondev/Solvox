add_library(svx_api_client INTERFACE)
add_library(svx::api::client ALIAS svx_api_client)

target_sources(
    svx_api_client
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include/desktop_api_placeholder.hpp"
)
target_compile_features(
    svx_api_client
    INTERFACE cxx_std_20
)
target_include_directories(
    svx_api_client
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

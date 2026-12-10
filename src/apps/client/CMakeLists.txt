add_library(svx_client_core STATIC core/client_core_smoke.cpp)
target_include_directories(
    svx_client_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core"
)
target_link_libraries(
    svx_client_core
    PUBLIC svx::api::client
)
svx_apply_host_cxx20_flags(svx_client_core)

add_executable(svx_client main.cpp)
target_link_libraries(
    svx_client
    PRIVATE svx_client_core svx::api::client
)
svx_apply_host_cxx20_flags(svx_client)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if(SVX_BUILD_DESKTOP_QT)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Network Quick Quick3D QuickControls2)
endif()

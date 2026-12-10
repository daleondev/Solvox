add_library(svx_simulation_core STATIC core/sim_core_stub.cpp)
target_include_directories(
    svx_simulation_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core"
)
target_link_libraries(
    svx_simulation_core
    PUBLIC svx::api::simulation
)
svx_apply_host_cxx20_flags(svx_simulation_core)

add_executable(svx_simulation main.cpp)
target_link_libraries(
    svx_simulation
    PRIVATE svx_simulation_core svx::api::simulation
)
svx_apply_host_cxx20_flags(svx_simulation)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

add_library(svx_sim_core STATIC core/sim_core_stub.cpp)

svx_apply_host_cxx20_flags(svx_sim_core)
target_include_directories(svx_sim_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")
target_link_libraries(svx_sim_core PUBLIC svx_desktop_api svx_sim_api)

if(SVX_TARGET_GROUP STREQUAL "sim-host-test")
    add_subdirectory(tests)
endif()

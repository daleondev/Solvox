add_library(svx_sim_api INTERFACE)

target_compile_features(svx_sim_api INTERFACE cxx_std_20)
target_include_directories(svx_sim_api INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

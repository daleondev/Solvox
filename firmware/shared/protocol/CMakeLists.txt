add_library(svx_protocol INTERFACE)

target_compile_features(svx_protocol INTERFACE cxx_std_20)
target_include_directories(svx_protocol INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

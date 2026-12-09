add_library(svx_desktop_api INTERFACE)

target_compile_features(svx_desktop_api INTERFACE cxx_std_20)
target_include_directories(svx_desktop_api INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(SVX_TARGET_GROUP STREQUAL "desktop-host-test" OR SVX_TARGET_GROUP STREQUAL "jetson-host-test")
    add_subdirectory(tests)
endif()

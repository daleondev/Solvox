add_library(svx_desktop_core STATIC src/core/client_core_smoke.cpp)

svx_apply_host_cxx20_flags(svx_desktop_core)
target_include_directories(svx_desktop_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/core")
target_link_libraries(svx_desktop_core PUBLIC svx_desktop_api)

if(SVX_TARGET_GROUP STREQUAL "desktop-host-test" OR SVX_TARGET_GROUP STREQUAL "desktop")
    add_subdirectory(tests)
endif()

if(SVX_BUILD_DESKTOP_QT)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Network Quick Quick3D QuickControls2)
endif()

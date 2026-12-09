add_subdirectory(cuda_core)
add_subdirectory(scanner_app)

if(SVX_TARGET_GROUP STREQUAL "jetson-host-test")
    add_subdirectory(tests)
endif()

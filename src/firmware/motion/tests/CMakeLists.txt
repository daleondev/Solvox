find_package(GTest REQUIRED)

add_executable(svx_motion_app_smoke_test test_app_smoke.cpp)
target_link_libraries(
    svx_motion_app_smoke_test
    PRIVATE GTest::gtest_main svx_motion_app
)
svx_apply_host_cxx20_flags(svx_motion_app_smoke_test)

add_executable(svx_motion_firmware_runner_test test_firmware_runner.cpp)
target_link_libraries(
    svx_motion_firmware_runner_test
    PRIVATE GTest::gtest_main svx_motion_app
)
svx_apply_host_cxx20_flags(svx_motion_firmware_runner_test)

include(GoogleTest)
gtest_discover_tests(svx_motion_app_smoke_test)
gtest_discover_tests(svx_motion_firmware_runner_test)

find_package(GTest REQUIRED)

add_executable(svx_firmware_protocol_smoke_test test_protocol_smoke.cpp)
target_link_libraries(
    svx_firmware_protocol_smoke_test
    PRIVATE GTest::gtest_main svx::firmware::protocol
)
svx_apply_host_cxx20_flags(svx_firmware_protocol_smoke_test)

add_executable(svx_firmware_protocol_comprehensive_test test_protocol_comprehensive.cpp)
target_link_libraries(
    svx_firmware_protocol_comprehensive_test
    PRIVATE GTest::gtest_main svx::firmware::protocol
)
svx_apply_host_cxx20_flags(svx_firmware_protocol_comprehensive_test)

include(GoogleTest)
gtest_discover_tests(svx_firmware_protocol_smoke_test)
gtest_discover_tests(svx_firmware_protocol_comprehensive_test)

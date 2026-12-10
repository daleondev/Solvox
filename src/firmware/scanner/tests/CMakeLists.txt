find_package(GTest REQUIRED)

add_executable(test_scanner_smoke test_scanner_smoke.cpp)
target_link_libraries(
    test_scanner_smoke
    PRIVATE GTest::gtest_main svx_scanner_app svx_cuda_core_cpuref
)
svx_apply_host_cxx20_flags(test_scanner_smoke)

add_test(NAME scanner-smoke COMMAND test_scanner_smoke)

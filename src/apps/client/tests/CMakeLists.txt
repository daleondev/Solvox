find_package(GTest REQUIRED)

add_executable(test_client_core_smoke test_client_core_smoke.cpp)
target_link_libraries(
    test_client_core_smoke
    PRIVATE GTest::gtest_main svx_client_core
)
svx_apply_host_cxx20_flags(test_client_core_smoke)

add_test(NAME client-core-smoke COMMAND test_client_core_smoke)

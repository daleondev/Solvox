find_package(GTest REQUIRED)

add_executable(test_client_api_smoke test_client_api_smoke.cpp)
target_link_libraries(
    test_client_api_smoke
    PRIVATE GTest::gtest_main svx::api::client
)
svx_apply_host_cxx20_flags(test_client_api_smoke)

add_test(NAME client-api-smoke COMMAND test_client_api_smoke)

find_package(GTest REQUIRED)

add_executable(test_client_api_comprehensive test_client_api_comprehensive.cpp)
target_link_libraries(
    test_client_api_comprehensive
    PRIVATE GTest::gtest_main svx::api::client
)
svx_apply_host_cxx20_flags(test_client_api_comprehensive)

add_test(NAME client-api-comprehensive COMMAND test_client_api_comprehensive)

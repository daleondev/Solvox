find_package(GTest REQUIRED)

add_executable(test_simulation_api_smoke test_simulation_api_smoke.cpp)
target_link_libraries(
    test_simulation_api_smoke
    PRIVATE GTest::gtest_main svx::api::simulation
)
svx_apply_host_cxx20_flags(test_simulation_api_smoke)

add_test(NAME simulation-api-smoke COMMAND test_simulation_api_smoke)

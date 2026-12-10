find_package(GTest REQUIRED)

add_executable(test_simulation_smoke test_simulation_smoke.cpp)
target_link_libraries(
    test_simulation_smoke
    PRIVATE GTest::gtest_main svx_simulation_core
)
svx_apply_host_cxx20_flags(test_simulation_smoke)

add_test(NAME simulation-smoke COMMAND test_simulation_smoke)

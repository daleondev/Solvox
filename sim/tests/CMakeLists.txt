find_package(GTest REQUIRED)

add_executable(test_sim_smoke test_sim_smoke.cpp)
svx_apply_host_cxx20_flags(test_sim_smoke)
target_link_libraries(test_sim_smoke PRIVATE GTest::gtest_main svx_sim_core)

add_test(NAME sim_smoke COMMAND test_sim_smoke)

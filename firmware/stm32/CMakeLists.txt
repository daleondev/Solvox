add_library(svx_stm32_app STATIC src/app/version.cpp)
target_include_directories(svx_stm32_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(SVX_TARGET_GROUP STREQUAL "stm32")
    add_executable(
        solvox_stm32 src/hal_stm32/hal_system_stm32.cpp src/hal_stm32/startup_stm32g431cbtx.cpp src/main.cpp
    )
    set_target_properties(solvox_stm32 PROPERTIES SUFFIX ".elf")
    target_link_libraries(solvox_stm32 PRIVATE svx_stm32_app)

    svx_apply_stm32_flags(svx_stm32_app)
    svx_apply_stm32_flags(solvox_stm32)
    target_link_options(
        solvox_stm32
        PRIVATE
        -nostartfiles
        --specs=nano.specs
        -Wl,--fatal-warnings
        -Wl,--gc-sections
        "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/solvox_stm32.map"
        -Wl,--print-memory-usage
        "-T${CMAKE_CURRENT_SOURCE_DIR}/linker/STM32G431CBTx_FLASH.ld"
    )
    add_custom_command(
        TARGET solvox_stm32
        POST_BUILD
        COMMAND arm-none-eabi-size --format=berkeley "$<TARGET_FILE:solvox_stm32>"
        VERBATIM
    )
elseif(SVX_TARGET_GROUP STREQUAL "stm32-host-test")
    svx_apply_host_cxx20_flags(svx_stm32_app)
    add_subdirectory(tests)
elseif(SVX_TARGET_GROUP STREQUAL "stm32-sim" OR SVX_TARGET_GROUP STREQUAL "sil")
    add_executable(solvox-stm32-sim src/hal_sim/hal_system_sim.cpp src/main.cpp)
    target_link_libraries(solvox-stm32-sim PRIVATE svx_stm32_app)

    svx_apply_host_cxx20_flags(svx_stm32_app)
    svx_apply_host_cxx20_flags(solvox-stm32-sim)

    if(SVX_TARGET_GROUP STREQUAL "stm32-sim" OR SVX_TARGET_GROUP STREQUAL "sil")
        add_test(NAME stm32-sim-smoke COMMAND solvox-stm32-sim)
        set_tests_properties(stm32-sim-smoke PROPERTIES LABELS "sil-e2e")
    endif()
else()
    message(FATAL_ERROR "Unsupported STM32 target group '${SVX_TARGET_GROUP}'")
endif()

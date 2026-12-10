add_library(svx_motion_app STATIC app/protocol_contract_check.cpp app/version.cpp)
target_include_directories(
    svx_motion_app
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(
    svx_motion_app
    PUBLIC svx::firmware::protocol
)

if(SVX_MOTION_PLATFORM STREQUAL "stm32")
    svx_apply_stm32_flags(svx_motion_app)

    add_library(svx_motion_hal STATIC hal/stm32/hal_factory.cpp hal/stm32/stm32_system_hal.cpp)
    target_include_directories(
        svx_motion_hal PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/hal/stm32"
    )

    add_library(svx_motion_osal STATIC osal/stm32/osal_factory.cpp osal/stm32/stm32_scheduler.cpp)
    target_include_directories(
        svx_motion_osal PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/osal/stm32"
    )

    svx_apply_stm32_flags(svx_motion_hal)
    svx_apply_stm32_flags(svx_motion_osal)

    add_executable(svx_firmware_motion hal/stm32/startup_stm32g431cbtx.cpp main.cpp)
    svx_apply_stm32_flags(svx_firmware_motion)
    target_link_libraries(svx_firmware_motion PRIVATE svx_motion_app svx_motion_hal svx_motion_osal)
    target_include_directories(
        svx_firmware_motion PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/hal/stm32"
                                    "${CMAKE_CURRENT_SOURCE_DIR}/osal/stm32"
    )
    target_link_options(
        svx_firmware_motion
        PRIVATE
        -nostartfiles
        --specs=nano.specs
        -Wl,--fatal-warnings
        -Wl,--gc-sections
        "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/svx_firmware_motion.map"
        -Wl,--print-memory-usage
        "-T${CMAKE_CURRENT_SOURCE_DIR}/linker/STM32G431CBTx_FLASH.ld"
    )
    set_target_properties(svx_firmware_motion PROPERTIES SUFFIX ".elf")
    add_custom_command(
        TARGET svx_firmware_motion
        POST_BUILD
        COMMAND arm-none-eabi-size --format=berkeley "$<TARGET_FILE:svx_firmware_motion>"
        # Keep this regex in sync with scripts/verify_stm32_elf.py.
        COMMAND
            sh -c
            "elf=\"$1\"; nm_output=$(arm-none-eabi-nm \"$elf\") || { echo \"arm-none-eabi-nm failed for $elf\" >&2; exit 1; }; if printf '%s\n' \"$nm_output\" | grep -E '(^|[[:space:]])(malloc|free|calloc|realloc|_malloc_r|_free_r|_calloc_r|_realloc_r|_sbrk|_(malloc|free|calloc|realloc|sbrk)_r|_Znwj|_Znaj|_Zn[wa]j[[:alnum:]_]*|__cxa_guard_acquire|__cxa_atexit|__aeabi_atexit)(@[^[:space:]]+)?$' >/dev/null; then echo \"Forbidden heap/runtime symbol found in $elf\" >&2; exit 1; fi"
            sh "$<TARGET_FILE:svx_firmware_motion>"
        VERBATIM
    )
else()
    svx_apply_host_cxx20_flags(svx_motion_app)

    add_library(svx_motion_hal STATIC hal/desktop/desktop_system_hal.cpp hal/desktop/hal_factory.cpp)
    target_include_directories(
        svx_motion_hal PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/hal/desktop"
    )

    add_library(svx_motion_osal STATIC osal/desktop/desktop_scheduler.cpp osal/desktop/osal_factory.cpp)
    target_include_directories(
        svx_motion_osal PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/osal/desktop"
    )

    svx_apply_host_cxx20_flags(svx_motion_hal)
    svx_apply_host_cxx20_flags(svx_motion_osal)

    add_executable(svx_firmware_motion main.cpp)
    svx_apply_host_cxx20_flags(svx_firmware_motion)
    target_link_libraries(svx_firmware_motion PRIVATE svx_motion_app svx_motion_hal svx_motion_osal)
    target_include_directories(
        svx_firmware_motion PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/hal/desktop"
                                    "${CMAKE_CURRENT_SOURCE_DIR}/osal/desktop"
    )

    if(SVX_BUILD_TESTS)
        add_subdirectory(tests)
        add_test(NAME motion-desktop-smoke COMMAND svx_firmware_motion)
    endif()
endif()

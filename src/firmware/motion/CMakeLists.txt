add_executable(svx_firmware_motion)

target_link_libraries(
    svx_firmware_motion
    PRIVATE
    svx::firmware::protocol
)

if(SVX_MOTION_PLATFORM STREQUAL "stm32")
    svx_apply_stm32_flags(svx_firmware_motion)

    target_sources(
        svx_firmware_motion
        PRIVATE
        startup_stm32g431cbtx.cpp
        main.cpp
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

    set_target_properties(
        svx_firmware_motion 
        PROPERTIES 
        SUFFIX ".elf"
    )

    add_custom_command(
        TARGET svx_firmware_motion
        POST_BUILD
        COMMAND arm-none-eabi-size --format=berkeley "$<TARGET_FILE:svx_firmware_motion>"
        VERBATIM
    )
elseif(SVX_MOTION_PLATFORM STREQUAL "desktop")
    svx_apply_host_cxx20_flags(svx_firmware_motion)

    target_sources(
        svx_firmware_motion
        PRIVATE
        main.cpp
    )

    target_link_libraries(
        svx_firmware_motion
        PRIVATE
        svx::api::simulation
    )
else()
    message(FATAL_ERROR "Unsupported motion platform '${SVX_MOTION_PLATFORM}'")
endif()

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_OBJCOPY arm-none-eabi-objcopy)
set(CMAKE_SIZE arm-none-eabi-size)
set(CMAKE_NM arm-none-eabi-nm)

if(NOT ARM_NONE_EABI_SYSROOT)
    if(DEFINED ENV{ARM_NONE_EABI_SYSROOT} AND NOT "$ENV{ARM_NONE_EABI_SYSROOT}" STREQUAL "")
        set(ARM_NONE_EABI_SYSROOT "$ENV{ARM_NONE_EABI_SYSROOT}")
    else()
        set(ARM_NONE_EABI_SYSROOT "/usr/lib/arm-none-eabi")
    endif()
endif()

if(NOT IS_DIRECTORY "${ARM_NONE_EABI_SYSROOT}")
    message(FATAL_ERROR "ARM_NONE_EABI_SYSROOT directory does not exist: ${ARM_NONE_EABI_SYSROOT}")
endif()

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ARM_NONE_EABI_SYSROOT)

set(CMAKE_FIND_ROOT_PATH "${ARM_NONE_EABI_SYSROOT}")

set(_stm32_cortex_m4f_flags "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
set(CMAKE_C_FLAGS_INIT "${_stm32_cortex_m4f_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_stm32_cortex_m4f_flags}")
set(CMAKE_ASM_FLAGS_INIT "${_stm32_cortex_m4f_flags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_stm32_cortex_m4f_flags}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

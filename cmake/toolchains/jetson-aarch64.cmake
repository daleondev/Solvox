set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# 1. Cross-Compiler (CUDA 10.2 verlangt zwingend GCC <= 8 als Host-Compiler)
#    Falls ein Yocto-SDK gesourced wurde, greift automatisch $ENV{CC} / $ENV{CXX}.
if(DEFINED ENV{CC} AND NOT "$ENV{CC}" STREQUAL "")
    # Yocto-SDK setzt CC oft inklusive Flags (z. B. "aarch64-poky-linux-gcc -mcpu=...")
    separate_arguments(_SDK_CC UNIX_COMMAND "$ENV{CC}")
    list(GET _SDK_CC 0 CMAKE_C_COMPILER)
else()
    find_program(CMAKE_C_COMPILER NAMES aarch64-linux-gnu-gcc-8 aarch64-linux-gnu-gcc REQUIRED)
endif()

if(DEFINED ENV{CXX} AND NOT "$ENV{CXX}" STREQUAL "")
    separate_arguments(_SDK_CXX UNIX_COMMAND "$ENV{CXX}")
    list(GET _SDK_CXX 0 CMAKE_CXX_COMPILER)
else()
    find_program(CMAKE_CXX_COMPILER NAMES aarch64-linux-gnu-g++-8 aarch64-linux-gnu-g++ REQUIRED)
endif()

# 2. Sysroot (per -DJETSON_SYSROOT=... oder aus dem Yocto-SDK)
if(DEFINED JETSON_SYSROOT AND NOT "${JETSON_SYSROOT}" STREQUAL "")
    set(CMAKE_SYSROOT "${JETSON_SYSROOT}")
elseif(DEFINED ENV{SDKTARGETSYSROOT} AND NOT "$ENV{SDKTARGETSYSROOT}" STREQUAL "")
    set(CMAKE_SYSROOT "$ENV{SDKTARGETSYSROOT}")
elseif(EXISTS "/opt/jetson-sysroot")
    set(CMAKE_SYSROOT "/opt/jetson-sysroot")
endif()

# Ohne vollständiges Target-Sysroot nur statische Bibliotheken beim Compiler-Check testen,
# damit CMake nicht beim Linken von crt1.o abbricht.
if(NOT DEFINED CMAKE_SYSROOT OR "${CMAKE_SYSROOT}" STREQUAL "")
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
endif()

# 3. CPU-Architektur-Flags für Jetson Nano (ARM Cortex-A57)
set(CMAKE_C_FLAGS_INIT   "-march=armv8-a+crc+simd -mtune=cortex-a57")
set(CMAKE_CXX_FLAGS_INIT "-march=armv8-a+crc+simd -mtune=cortex-a57")

# 4. CUDA 10.2 Cross-Compile-Konfiguration (Target: aarch64 + Maxwell sm_53)
set(_CUDA_ROOT "/usr/local/cuda-10.2")
if(DEFINED ENV{CUDA_HOME} AND EXISTS "$ENV{CUDA_HOME}")
    set(_CUDA_ROOT "$ENV{CUDA_HOME}")
elseif(NOT EXISTS "${_CUDA_ROOT}" AND EXISTS "/usr/local/cuda")
    set(_CUDA_ROOT "/usr/local/cuda")
endif()

set(_CUDA_TARGET_DIR "${_CUDA_ROOT}/targets/aarch64-linux")

if(EXISTS "${_CUDA_ROOT}/bin/nvcc")
    set(CMAKE_CUDA_COMPILER "${_CUDA_ROOT}/bin/nvcc" CACHE FILEPATH "CUDA nvcc compiler")
endif()

# nvcc erkennt das Zielsystem aarch64 automatisch anhand des Cross-Host-Compilers
set(CMAKE_CUDA_HOST_COMPILER "${CMAKE_CXX_COMPILER}" CACHE FILEPATH "CUDA host C++ compiler")
set(CMAKE_CUDA_ARCHITECTURES "53" CACHE STRING "Jetson Nano Maxwell GPU architecture")
set(CMAKE_CUDA_FLAGS_INIT "-Xcompiler=-march=armv8-a+crc+simd")

if(EXISTS "${_CUDA_TARGET_DIR}")
    set(CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES "${_CUDA_TARGET_DIR}/include" CACHE PATH "" FORCE)
    list(APPEND CMAKE_SYSTEM_INCLUDE_PATH "${_CUDA_TARGET_DIR}/include")
    list(APPEND CMAKE_SYSTEM_LIBRARY_PATH "${_CUDA_TARGET_DIR}/lib" "${_CUDA_TARGET_DIR}/lib/stubs")
endif()

# 5. Suchpfade strikt auf Target-Sysroot & ARM64-CUDA begrenzen (keine Host-Libs einmischen)
list(APPEND CMAKE_FIND_ROOT_PATH "${_CUDA_TARGET_DIR}")
if(DEFINED CMAKE_SYSROOT AND NOT "${CMAKE_SYSROOT}" STREQUAL "")
    list(PREPEND CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
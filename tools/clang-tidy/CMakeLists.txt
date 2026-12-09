
# Optional override; empty means automatic selection.
set(CLANG_TOOLCHAIN_BIN_DIR "" CACHE PATH
    "Directory containing matching clang-tidy and llvm-config"
)

# Find available LLVM/Clang installations.
if(CLANG_TOOLCHAIN_BIN_DIR)
    set(_candidates "${CLANG_TOOLCHAIN_BIN_DIR}")
else()
    file(GLOB _versioned_bins LIST_DIRECTORIES TRUE
        "/usr/lib/llvm*/bin"
        "/opt/llvm*/bin"
    )

    list(SORT _versioned_bins
        COMPARE NATURAL ORDER DESCENDING
    )

    set(_candidates
        "/usr/bin"
        ${_versioned_bins}
    )
endif()

# Select the first complete, version-compatible installation.
unset(_selected_bin)

foreach(_bin IN LISTS _candidates)
    if(NOT EXISTS "${_bin}/llvm-config"
       OR NOT EXISTS "${_bin}/clang-tidy"
       OR NOT EXISTS "${_bin}/run-clang-tidy")
        continue()
    endif()

    # Get LLVM configuration directory.
    execute_process(
        COMMAND "${_bin}/llvm-config" --cmakedir
        OUTPUT_VARIABLE _llvm_cmake
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _result
        ERROR_QUIET
    )

    if(NOT _result EQUAL 0)
        continue()
    endif()

    get_filename_component(_clang_cmake
        "${_llvm_cmake}/../clang"
        ABSOLUTE
    )

    if(NOT EXISTS "${_llvm_cmake}/LLVMConfig.cmake"
       OR NOT EXISTS "${_clang_cmake}/ClangConfig.cmake")
        continue()
    endif()

    # Determine LLVM version.
    execute_process(
        COMMAND "${_bin}/llvm-config" --version
        OUTPUT_VARIABLE _llvm_version
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _llvm_result
        ERROR_QUIET
    )

    if(NOT _llvm_result EQUAL 0)
        continue()
    endif()

    # Determine clang-tidy version.
    execute_process(
        COMMAND "${_bin}/clang-tidy" --version
        OUTPUT_VARIABLE _tidy_version
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _tidy_result
        ERROR_QUIET
    )

    if(NOT _tidy_result EQUAL 0)
        continue()
    endif()

    # Extract full LLVM version from clang-tidy output.
    string(REGEX MATCH
        "LLVM version[ \t]+([0-9]+\\.[0-9]+\\.[0-9]+)"
        _tidy_match
        "${_tidy_version}"
    )

    if(NOT _tidy_match)
        continue()
    endif()

    set(_tidy_llvm_version "${CMAKE_MATCH_1}")

    # Require identical LLVM and clang-tidy versions.
    if(NOT _llvm_version VERSION_EQUAL _tidy_llvm_version)
        continue()
    endif()

    set(_selected_bin "${_bin}")
    break()
endforeach()

if(NOT _selected_bin)
    message(FATAL_ERROR
        "No matching LLVM/Clang development toolchain found"
    )
endif()

# Prevent stale paths from previous CMake configurations.
set(LLVM_DIR "${_llvm_cmake}" CACHE PATH
    "Selected LLVM CMake configuration" FORCE
)

set(Clang_DIR "${_clang_cmake}" CACHE PATH
    "Selected Clang CMake configuration" FORCE
)

# Load matching LLVM/Clang development packages.
find_package(LLVM "${_llvm_version}" EXACT REQUIRED CONFIG)
find_package(Clang "${_llvm_version}" EXACT REQUIRED CONFIG)

message(STATUS "LLVM version: ${LLVM_PACKAGE_VERSION}")
message(STATUS "LLVM config: ${LLVM_DIR}")
message(STATUS "Clang config: ${Clang_DIR}")
message(STATUS "clang-tidy: ${_selected_bin}/clang-tidy")

# Export executables to the parent CMakeLists.txt.
set(CLANG_TIDY_EXECUTABLE
    "${_selected_bin}/clang-tidy"
    PARENT_SCOPE
)

set(RUN_CLANG_TIDY_EXECUTABLE
    "${_selected_bin}/run-clang-tidy"
    PARENT_SCOPE
)

# Build custom clang-tidy plugin.
add_library(custom-style MODULE
    BraceInitializationCheck.cpp
)

if(NOT LLVM_ENABLE_RTTI)
    target_compile_options(custom-style PRIVATE -fno-rtti)
endif()

target_compile_features(custom-style PRIVATE
    cxx_std_20
)

target_include_directories(custom-style SYSTEM PRIVATE
    ${LLVM_INCLUDE_DIRS}
    ${CLANG_INCLUDE_DIRS}
)

target_link_libraries(custom-style PRIVATE
    clang-cpp
    LLVM
)

set_target_properties(custom-style PROPERTIES
    PREFIX ""
)

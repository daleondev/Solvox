if(SVX_TARGET STREQUAL "cuda-core")
    add_library(svx_cuda_core STATIC src/cuda_core_cpuref_stub.cpp)
    svx_apply_cuda_cpuref_cxx14_flags(svx_cuda_core)
    target_include_directories(svx_cuda_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

    if(NOT SVX_ALLOW_HOST_ARCH_CUDA_COMPILE_CHECK)
        install(TARGETS svx_cuda_core ARCHIVE DESTINATION lib)
        install(FILES include/cuda_core_api.h DESTINATION include)
    endif()
else()
    add_library(svx_cuda_core_cpuref STATIC src/cuda_core_cpuref_stub.cpp)
    svx_apply_cuda_cpuref_cxx14_flags(svx_cuda_core_cpuref)
    target_include_directories(svx_cuda_core_cpuref PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_include_directories(svx_cuda_core_cpuref SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

    add_library(svx_cuda_core_api_c11_check OBJECT src/cuda_core_api_c11_check.c)
    target_include_directories(svx_cuda_core_api_c11_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    set_target_properties(
        svx_cuda_core_api_c11_check
        PROPERTIES C_EXTENSIONS OFF
                   C_STANDARD 11
                   C_STANDARD_REQUIRED ON
    )
    target_compile_options(svx_cuda_core_api_c11_check PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

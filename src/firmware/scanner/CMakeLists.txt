add_subdirectory(cuda_core)

add_executable(svx_firmware_scanner)

target_sources(
    svx_firmware_scanner
    PRIVATE
    main.cpp
)

target_link_libraries(
    svx_firmware_scanner
    PRIVATE
    svx::api::client
    svx::firmware::protocol
    svx_cuda_core_cpuref
    svx_cuda_core_api_c11_check
)

svx_apply_host_cxx20_flags(svx_firmware_scanner)

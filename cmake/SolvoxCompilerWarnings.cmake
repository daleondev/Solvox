function(svx_apply_stm32_flags target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    set_target_properties(
        ${target}
        PROPERTIES CXX_EXTENSIONS OFF
                   CXX_STANDARD 20
                   CXX_STANDARD_REQUIRED ON
    )
    target_compile_options(
        ${target}
        PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
                $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
                -fno-exceptions
                -ffunction-sections
                -fdata-sections
                -Wall
                -Wextra
                -Wconversion
                -Wdouble-promotion
                -Werror
    )
endfunction()

function(svx_apply_host_cxx20_flags target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    set_target_properties(
        ${target}
        PROPERTIES CXX_EXTENSIONS OFF
                   CXX_STANDARD 20
                   CXX_STANDARD_REQUIRED ON
    )
    target_compile_options(
        ${target}
        PRIVATE -Wall
                -Wextra
                -Wconversion
                -Wdouble-promotion
                -Werror
    )
endfunction()

function(svx_apply_cuda_cpuref_cxx14_flags target)
    target_compile_features(${target} PRIVATE cxx_std_14)
    set_target_properties(
        ${target}
        PROPERTIES CXX_EXTENSIONS OFF
                   CXX_STANDARD 14
                   CXX_STANDARD_REQUIRED ON
    )
    target_compile_options(
        ${target}
        PRIVATE -Wall
                -Wextra
                -Wconversion
                -Wdouble-promotion
                -Werror
    )
endfunction()

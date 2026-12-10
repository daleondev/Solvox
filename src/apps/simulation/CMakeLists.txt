add_executable(svx_simulation)

svx_apply_host_cxx20_flags(svx_simulation)

target_sources(
    svx_simulation
    PRIVATE
    main.cpp
)

target_link_libraries(
    svx_simulation 
    PUBLIC 
    svx::api::simulation
)

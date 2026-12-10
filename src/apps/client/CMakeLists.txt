add_executable(svx_client)

svx_apply_host_cxx20_flags(svx_client)

target_sources(
    svx_client
    PRIVATE
    main.cpp
)

target_link_libraries(
    svx_client 
    PUBLIC 
    svx::api::client
)

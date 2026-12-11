add_library(svx_api_client INTERFACE)
add_library(svx::api::client ALIAS svx_api_client)

target_sources(
    svx_api_client
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/types.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/wire.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/crc32c.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/auth.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/messages.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/codec.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/FrameReader.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/MeshStreamValidator.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/api/client/client_api.hpp"
)
target_compile_features(
    svx_api_client
    INTERFACE cxx_std_20
)
target_include_directories(
    svx_api_client
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

add_library(svx_firmware_protocol INTERFACE)
add_library(svx::firmware::protocol ALIAS svx_firmware_protocol)

target_sources(
    svx_firmware_protocol
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/types.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/crc16.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/wire.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/messages.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/codec.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/slave_staging.hpp"
              "${CMAKE_CURRENT_SOURCE_DIR}/include/svx/firmware/protocol/protocol.hpp"
)
target_compile_features(
    svx_firmware_protocol
    INTERFACE cxx_std_20
)
target_include_directories(
    svx_firmware_protocol
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(SVX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

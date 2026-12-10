#pragma once

#include <cstddef>
#include <cstdint>

namespace svx::api::simulation
{
    inline constexpr std::uint16_t PROTOCOL_VERSION{ 1U };
    inline constexpr std::size_t MAX_DATAGRAM_BYTES{ 4096U };
} // namespace svx::api::simulation

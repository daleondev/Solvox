#ifndef SVX_PROTOCOL_PROTOCOL_PLACEHOLDER_HPP
#define SVX_PROTOCOL_PROTOCOL_PLACEHOLDER_HPP

#include <cstddef>
#include <cstdint>

namespace svx::protocol
{
    inline constexpr std::uint16_t PROTOCOL_VERSION{ 1U };
    inline constexpr std::size_t FRAME_MTU{ 256U };
} // namespace svx::protocol

#endif

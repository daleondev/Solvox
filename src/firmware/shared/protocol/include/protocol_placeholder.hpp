#ifndef SVX_PROTOCOL_PROTOCOL_PLACEHOLDER_HPP
#define SVX_PROTOCOL_PROTOCOL_PLACEHOLDER_HPP

#include <cstddef>
#include <cstdint>

namespace svx::firmware::protocol
{
    inline constexpr std::uint16_t PROTOCOL_VERSION{ 1U };
    inline constexpr std::size_t FRAME_MTU{ 64U };
} // namespace svx::firmware::protocol

#endif

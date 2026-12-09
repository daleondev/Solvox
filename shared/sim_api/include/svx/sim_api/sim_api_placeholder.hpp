#ifndef SVX_SIM_API_SIM_API_PLACEHOLDER_HPP
#define SVX_SIM_API_SIM_API_PLACEHOLDER_HPP

#include <cstddef>
#include <cstdint>

namespace svx::sim_api
{
    inline constexpr std::uint16_t PROTOCOL_VERSION{ 1U };
    inline constexpr std::size_t MAX_DATAGRAM_BYTES{ 4096U };
} // namespace svx::sim_api

#endif

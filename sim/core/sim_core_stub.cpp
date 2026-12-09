#include "sim_core_stub.hpp"

#include "svx/sim_api/sim_api_placeholder.hpp"

namespace svx::sim
{
    std::uint16_t simCoreSmokeValue() noexcept { return svx::sim_api::PROTOCOL_VERSION; }
} // namespace svx::sim

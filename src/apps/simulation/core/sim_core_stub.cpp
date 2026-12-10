#include "sim_core_stub.hpp"

#include "sim_api_placeholder.hpp"

namespace svx::sim
{
    std::uint16_t simCoreSmokeValue() noexcept { return svx::api::simulation::PROTOCOL_VERSION; }
} // namespace svx::sim

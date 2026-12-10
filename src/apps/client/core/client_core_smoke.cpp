#include "client_core_smoke.hpp"

#include "desktop_api_placeholder.hpp"

namespace svx::client
{
    int clientCoreSmokeValue() noexcept
    {
        constexpr int versionBase{ 1000 };
        return versionBase + static_cast<int>(svx::api::client::API_VERSION_MINOR);
    }
} // namespace svx::client

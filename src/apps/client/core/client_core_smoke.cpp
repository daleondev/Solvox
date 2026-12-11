#include "client_core_smoke.hpp"

#include "svx/api/client/client_api.hpp"

namespace svx::client
{
    int clientCoreSmokeValue() noexcept
    {
        static_assert(svx::api::client::API_VERSION_MAJOR == 1U);
        static_assert(svx::api::client::API_VERSION_MINOR == 0U);
        constexpr int versionBase{ 1000 };
        return versionBase + static_cast<int>(svx::api::client::API_VERSION_MAJOR);
    }
} // namespace svx::client

#include "client_core_smoke.hpp"

#include "svx/desktop_api/desktop_api_placeholder.hpp"

namespace svx::desktop
{
    int clientCoreSmokeValue() noexcept
    {
        constexpr int versionBase{ 1000 };
        return versionBase + static_cast<int>(svx::desktop_api::API_VERSION_MINOR);
    }
} // namespace svx::desktop

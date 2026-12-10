#include "scanner_smoke.hpp"

#include "cuda_core_api.h"

namespace svx::scanner
{
    int platformMarker() noexcept;

    int scannerSmokeValue() noexcept
    {
        const svx_abi_version_t abiVersion{ svx_get_abi_version() };
        return platformMarker() + static_cast<int>(abiVersion.major + abiVersion.minor);
    }
} // namespace svx::scanner

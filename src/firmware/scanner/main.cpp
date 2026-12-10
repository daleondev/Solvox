#include "cuda_core_api.h"
#include "scanner_smoke.hpp"

int main()
{
    const svx_abi_version_t abiVersion{ svx_get_abi_version() };
    return abiVersion.major == 0U && svx::scanner::scannerSmokeValue() > 0 ? 0 : 1;
}

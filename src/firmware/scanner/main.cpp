#include "cuda_core_api.h"

int main()
{
    const svx_abi_version_t abiVersion{ svx_get_abi_version() };
    (void)abiVersion;
    return 0;
}

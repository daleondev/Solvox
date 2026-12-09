#ifndef CUDA_CORE_API_H
#define CUDA_CORE_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct svx_abi_version
{
    uint16_t major;
    uint16_t minor;
} svx_abi_version_t;

svx_abi_version_t svx_get_abi_version(void);

#ifdef __cplusplus
}
#endif

#endif

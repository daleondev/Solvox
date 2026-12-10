#include <gtest/gtest.h>

#include "cuda_core_api.h"
#include "scanner_smoke.hpp"

TEST(ScannerSmoke, LoadsScannerApplication) { EXPECT_EQ(3, svx::scanner::scannerSmokeValue()); }

TEST(ScannerSmoke, ExposesCudaCoreAbi)
{
    const svx_abi_version_t version{ svx_get_abi_version() };
    EXPECT_EQ(0U, version.major);
    EXPECT_EQ(1U, version.minor);
}

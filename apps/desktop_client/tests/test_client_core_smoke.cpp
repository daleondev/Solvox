#include <gtest/gtest.h>

#include "client_core_smoke.hpp"

TEST(ClientCoreSmoke, RunsWithoutQt) { EXPECT_EQ(1001, svx::desktop::clientCoreSmokeValue()); }

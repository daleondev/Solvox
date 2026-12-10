#include <gtest/gtest.h>

#include "sim_core_stub.hpp"

TEST(SimSmoke, LoadsSimulationCore) { EXPECT_EQ(1U, svx::sim::simCoreSmokeValue()); }

#include <gtest/gtest.h>

#include "sim_api_placeholder.hpp"

TEST(SimulationApiSmoke, ExposesPlaceholderConstraints)
{
    EXPECT_EQ(1U, svx::api::simulation::PROTOCOL_VERSION);
    EXPECT_EQ(4096U, svx::api::simulation::MAX_DATAGRAM_BYTES);
}

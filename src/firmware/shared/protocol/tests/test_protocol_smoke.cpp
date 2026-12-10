#include "protocol_placeholder.hpp"

#include <gtest/gtest.h>

TEST(FirmwareProtocol, ContractConstantsMatchMotionLink)
{
    EXPECT_EQ(svx::firmware::protocol::PROTOCOL_VERSION, 1U);
    EXPECT_EQ(svx::firmware::protocol::FRAME_MTU, 64U);
}

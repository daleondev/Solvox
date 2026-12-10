#include "app/version.hpp"

#include <gtest/gtest.h>

TEST(AppSmoke, ReportsMilestoneOneFirmwareVersion)
{
    constexpr auto version{ svx::stm32::app::firmwareVersion() };

    EXPECT_EQ(version.major, 0U);
    EXPECT_EQ(version.minor, 1U);
    EXPECT_EQ(version.patch, 0U);
}

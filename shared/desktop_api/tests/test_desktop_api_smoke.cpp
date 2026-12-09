#include <gtest/gtest.h>

#include "svx/desktop_api/desktop_api_placeholder.hpp"

TEST(DesktopApiSmoke, ExposesPlaceholderVersion)
{
    EXPECT_EQ(0U, svx::desktop_api::API_VERSION_MAJOR);
    EXPECT_EQ(1U, svx::desktop_api::API_VERSION_MINOR);
}

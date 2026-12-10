#include <gtest/gtest.h>

#include "desktop_api_placeholder.hpp"

TEST(ClientApiSmoke, ExposesPlaceholderVersion)
{
    EXPECT_EQ(0U, svx::api::client::API_VERSION_MAJOR);
    EXPECT_EQ(1U, svx::api::client::API_VERSION_MINOR);
}

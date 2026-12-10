#include "desktop_api_placeholder.hpp"

int main()
{
    constexpr int versionBase{ 1000 };
    return versionBase + static_cast<int>(svx::api::client::API_VERSION_MINOR);
}
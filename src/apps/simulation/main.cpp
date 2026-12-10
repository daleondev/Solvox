#include "sim_api_placeholder.hpp"

int main()
{
    constexpr int versionBase{ 1000 };
    return versionBase + static_cast<int>(svx::api::simulation::PROTOCOL_VERSION);
}
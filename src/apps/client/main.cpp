#include "client_core_smoke.hpp"

int main()
{
    constexpr int expectedSmokeValue{ 1001 };
    return svx::client::clientCoreSmokeValue() == expectedSmokeValue ? 0 : 1;
}
#include "HalFactory.hpp"
#include "OsalFactory.hpp"
#include "app/FirmwareRunner.hpp"

int main()
{
    auto& halBundle{ svx::stm32::hal::HalFactory::create() };
    auto& osalBundle{ svx::stm32::osal::OsalFactory::create() };
    static svx::stm32::app::FirmwareRunner runner{ halBundle, osalBundle };
    runner.run();
    return 0;
}

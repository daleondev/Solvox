#include "app/firmware_runner.hpp"
#include "hal_factory.hpp"
#include "osal_factory.hpp"

int main()
{
    auto& halBundle{ svx::stm32::hal::HalFactory::create() };
    auto& osalBundle{ svx::stm32::osal::OsalFactory::create() };
    static svx::stm32::app::FirmwareRunner runner{ halBundle, osalBundle };
    runner.run();
    return 0;
}

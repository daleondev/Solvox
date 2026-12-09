#include "app/firmware_runner.hpp"
#include "hal_factory.hpp"
#include "osal_factory.hpp"

int main()
{
    auto& hal{ svx::stm32::hal::HalFactory::create() };
    auto& osal{ svx::stm32::osal::OsalFactory::create() };
    static svx::stm32::app::FirmwareRunner runner{ hal, osal };
    runner.run();
    return 0;
}

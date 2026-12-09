#include "app/version.hpp"
#include "hal/hal_system.hpp"

int main()
{
    svx::stm32::hal::initSystem();
    const auto version{ svx::stm32::app::firmwareVersion() };
    static_cast<void>(version);
    svx::stm32::hal::idleWait();
    return 0;
}

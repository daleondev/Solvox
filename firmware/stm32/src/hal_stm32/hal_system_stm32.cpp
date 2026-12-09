#include "hal/hal_system.hpp"

namespace svx::stm32::hal
{

    void initSystem() noexcept {}

    void idleWait() noexcept
    {
        for (;;) {
            __asm volatile("wfi");
        }
    }

} // namespace svx::stm32::hal

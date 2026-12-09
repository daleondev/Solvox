#include "stm32_system_hal.hpp"

namespace svx::stm32::hal
{

    void Stm32SystemHal::initSystem() noexcept { m_initialized = true; }

    void Stm32SystemHal::idleWait() noexcept
    {
        m_idling = true;
        for (;;) {
            __asm volatile("wfi");
        }
    }

} // namespace svx::stm32::hal

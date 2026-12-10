#include "desktop_system_hal.hpp"

namespace svx::stm32::hal
{

    void DesktopSystemHal::initSystem() noexcept { m_initialized = true; }

    void DesktopSystemHal::idleWait() noexcept { ++m_idleCycles; }

} // namespace svx::stm32::hal

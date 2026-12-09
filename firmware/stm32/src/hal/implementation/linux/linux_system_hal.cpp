#include "linux_system_hal.hpp"

namespace svx::stm32::hal
{

    void LinuxSystemHal::initSystem() noexcept { m_initialized = true; }

    void LinuxSystemHal::idleWait() noexcept { ++m_idleCycles; }

} // namespace svx::stm32::hal

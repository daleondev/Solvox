#include "desktop_scheduler.hpp"

namespace svx::stm32::osal
{

    void DesktopScheduler::start() noexcept { m_started = true; }

    std::uint32_t DesktopScheduler::tickCountMs() const noexcept { return m_tickCountMs; }

} // namespace svx::stm32::osal

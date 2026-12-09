#include "linux_scheduler.hpp"

namespace svx::stm32::osal
{

    void LinuxScheduler::start() noexcept { m_started = true; }

    std::uint32_t LinuxScheduler::tickCountMs() const noexcept { return m_tickCountMs; }

} // namespace svx::stm32::osal

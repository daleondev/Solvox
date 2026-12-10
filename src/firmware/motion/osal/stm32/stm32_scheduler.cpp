#include "stm32_scheduler.hpp"

namespace svx::stm32::osal
{

    void Stm32Scheduler::start() noexcept { m_started = true; }

    std::uint32_t Stm32Scheduler::tickCountMs() const noexcept { return m_tickCountMs; }

} // namespace svx::stm32::osal

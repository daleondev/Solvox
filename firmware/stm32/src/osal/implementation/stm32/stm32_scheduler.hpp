#pragma once

#include "osal/osal_concepts.hpp"

#include <cstdint>

namespace svx::stm32::osal
{

    class Stm32Scheduler final
    {
      public:
        constexpr Stm32Scheduler() noexcept = default;

        void start() noexcept;
        [[nodiscard]] std::uint32_t tickCountMs() const noexcept;
        [[nodiscard]] constexpr bool isStarted() const noexcept { return m_started; }

      private:
        bool m_started{ false };
        std::uint32_t m_tickCountMs{ 0U };
    };

    static_assert(OsalScheduler<Stm32Scheduler>);

} // namespace svx::stm32::osal

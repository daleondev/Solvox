#pragma once

#include "osal/osal_concepts.hpp"

#include <cstdint>

namespace svx::stm32::osal
{

    class LinuxScheduler final
    {
      public:
        constexpr LinuxScheduler() noexcept = default;

        void start() noexcept;
        [[nodiscard]] std::uint32_t tickCountMs() const noexcept;
        [[nodiscard]] constexpr bool isStarted() const noexcept { return m_started; }

      private:
        bool m_started{ false };
        std::uint32_t m_tickCountMs{ 0U };
    };

    static_assert(OsalScheduler<LinuxScheduler>);

} // namespace svx::stm32::osal

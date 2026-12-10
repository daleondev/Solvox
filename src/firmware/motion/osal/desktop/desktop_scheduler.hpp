#pragma once

#include "osal/concepts.hpp"

#include <cstdint>

namespace svx::stm32::osal
{

    class DesktopScheduler final
    {
      public:
        constexpr DesktopScheduler() noexcept = default;

        void start() noexcept;
        [[nodiscard]] std::uint32_t tickCountMs() const noexcept;
        [[nodiscard]] constexpr bool isStarted() const noexcept { return m_started; }

      private:
        bool m_started{ false };
        std::uint32_t m_tickCountMs{ 0U };
    };

    static_assert(OsalScheduler<DesktopScheduler>);

} // namespace svx::stm32::osal

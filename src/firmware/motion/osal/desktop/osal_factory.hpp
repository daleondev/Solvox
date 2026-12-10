#pragma once

#include "desktop_scheduler.hpp"
#include "osal/concepts.hpp"

#include <type_traits>

namespace svx::stm32::osal
{

    class DesktopOsalBundle final
    {
      public:
        constexpr DesktopOsalBundle() noexcept = default;
        ~DesktopOsalBundle() = default;
        DesktopOsalBundle(const DesktopOsalBundle&) = delete;
        DesktopOsalBundle& operator=(const DesktopOsalBundle&) = delete;
        DesktopOsalBundle(DesktopOsalBundle&&) = delete;
        DesktopOsalBundle& operator=(DesktopOsalBundle&&) = delete;

        [[nodiscard]] constexpr DesktopScheduler& scheduler() noexcept { return m_scheduler; }
        [[nodiscard]] constexpr const DesktopScheduler& scheduler() const noexcept { return m_scheduler; }

      private:
        DesktopScheduler m_scheduler{};
    };

    static_assert(OsalBundle<DesktopOsalBundle>);
    static_assert(std::is_trivially_destructible_v<DesktopOsalBundle>);

    class OsalFactory final
    {
      public:
        OsalFactory() = delete;

        [[nodiscard]] static DesktopOsalBundle& create() noexcept;
    };

} // namespace svx::stm32::osal

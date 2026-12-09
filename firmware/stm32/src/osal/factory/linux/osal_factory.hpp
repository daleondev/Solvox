#pragma once

#include "linux_scheduler.hpp"
#include "osal/osal_concepts.hpp"

#include <type_traits>

namespace svx::stm32::osal
{

    class LinuxOsalBundle final
    {
      public:
        constexpr LinuxOsalBundle() noexcept = default;
        ~LinuxOsalBundle() = default;
        LinuxOsalBundle(const LinuxOsalBundle&) = delete;
        LinuxOsalBundle& operator=(const LinuxOsalBundle&) = delete;
        LinuxOsalBundle(LinuxOsalBundle&&) = delete;
        LinuxOsalBundle& operator=(LinuxOsalBundle&&) = delete;

        [[nodiscard]] constexpr LinuxScheduler& scheduler() noexcept { return m_scheduler; }
        [[nodiscard]] constexpr const LinuxScheduler& scheduler() const noexcept { return m_scheduler; }

      private:
        LinuxScheduler m_scheduler{};
    };

    static_assert(OsalBundle<LinuxOsalBundle>);
    static_assert(std::is_trivially_destructible_v<LinuxOsalBundle>);

    class OsalFactory final
    {
      public:
        OsalFactory() = delete;

        [[nodiscard]] static LinuxOsalBundle& create() noexcept;
    };

} // namespace svx::stm32::osal

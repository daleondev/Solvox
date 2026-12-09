#pragma once

#include "osal/osal_concepts.hpp"
#include "stm32_scheduler.hpp"

#include <type_traits>

namespace svx::stm32::osal
{

    class Stm32OsalBundle final
    {
      public:
        constexpr Stm32OsalBundle() noexcept = default;
        ~Stm32OsalBundle() = default;
        Stm32OsalBundle(const Stm32OsalBundle&) = delete;
        Stm32OsalBundle& operator=(const Stm32OsalBundle&) = delete;
        Stm32OsalBundle(Stm32OsalBundle&&) = delete;
        Stm32OsalBundle& operator=(Stm32OsalBundle&&) = delete;

        [[nodiscard]] constexpr Stm32Scheduler& scheduler() noexcept { return m_scheduler; }
        [[nodiscard]] constexpr const Stm32Scheduler& scheduler() const noexcept { return m_scheduler; }

      private:
        Stm32Scheduler m_scheduler{};
    };

    static_assert(OsalBundle<Stm32OsalBundle>);
    static_assert(std::is_trivially_destructible_v<Stm32OsalBundle>);

    class OsalFactory final
    {
      public:
        OsalFactory() = delete;

        [[nodiscard]] static Stm32OsalBundle& create() noexcept;
    };

} // namespace svx::stm32::osal

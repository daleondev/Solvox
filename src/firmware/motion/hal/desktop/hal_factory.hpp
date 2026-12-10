#pragma once

#include "desktop_system_hal.hpp"
#include "hal/concepts.hpp"

#include <type_traits>

namespace svx::stm32::hal
{
    class DesktopHalBundle final
    {
      public:
        constexpr DesktopHalBundle() noexcept = default;

        [[nodiscard]] constexpr DesktopSystemHal& system() noexcept { return m_system; }
        [[nodiscard]] constexpr const DesktopSystemHal& system() const noexcept { return m_system; }

      private:
        DesktopSystemHal m_system{};
    };

    static_assert(HalBundle<DesktopHalBundle>);
    static_assert(std::is_trivially_destructible_v<DesktopHalBundle>);

    class HalFactory final
    {
      public:
        HalFactory() = delete;

        [[nodiscard]] static DesktopHalBundle& create() noexcept;
    };
} // namespace svx::stm32::hal

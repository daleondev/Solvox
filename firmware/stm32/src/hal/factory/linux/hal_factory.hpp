#pragma once

#include "hal/hal_concepts.hpp"
#include "linux_system_hal.hpp"

#include <type_traits>

namespace svx::stm32::hal
{

    class LinuxHalBundle final
    {
      public:
        constexpr LinuxHalBundle() noexcept = default;
        ~LinuxHalBundle() = default;
        LinuxHalBundle(const LinuxHalBundle&) = delete;
        LinuxHalBundle& operator=(const LinuxHalBundle&) = delete;
        LinuxHalBundle(LinuxHalBundle&&) = delete;
        LinuxHalBundle& operator=(LinuxHalBundle&&) = delete;

        [[nodiscard]] constexpr LinuxSystemHal& system() noexcept { return m_system; }
        [[nodiscard]] constexpr const LinuxSystemHal& system() const noexcept { return m_system; }

      private:
        LinuxSystemHal m_system{};
    };

    static_assert(HalBundle<LinuxHalBundle>);
    static_assert(std::is_trivially_destructible_v<LinuxHalBundle>);

    class HalFactory final
    {
      public:
        HalFactory() = delete;

        [[nodiscard]] static LinuxHalBundle& create() noexcept;
    };

} // namespace svx::stm32::hal

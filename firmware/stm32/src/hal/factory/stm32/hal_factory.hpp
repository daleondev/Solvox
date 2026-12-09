#pragma once

#include "hal/hal_concepts.hpp"
#include "stm32_system_hal.hpp"

#include <type_traits>

namespace svx::stm32::hal
{

    class Stm32HalBundle final
    {
      public:
        constexpr Stm32HalBundle() noexcept = default;
        ~Stm32HalBundle() = default;
        Stm32HalBundle(const Stm32HalBundle&) = delete;
        Stm32HalBundle& operator=(const Stm32HalBundle&) = delete;
        Stm32HalBundle(Stm32HalBundle&&) = delete;
        Stm32HalBundle& operator=(Stm32HalBundle&&) = delete;

        [[nodiscard]] constexpr Stm32SystemHal& system() noexcept { return m_system; }
        [[nodiscard]] constexpr const Stm32SystemHal& system() const noexcept { return m_system; }

      private:
        Stm32SystemHal m_system{};
    };

    static_assert(HalBundle<Stm32HalBundle>);
    static_assert(std::is_trivially_destructible_v<Stm32HalBundle>);

    class HalFactory final
    {
      public:
        HalFactory() = delete;

        [[nodiscard]] static Stm32HalBundle& create() noexcept;
    };

} // namespace svx::stm32::hal

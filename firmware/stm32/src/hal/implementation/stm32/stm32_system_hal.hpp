#pragma once

#include "hal/hal_concepts.hpp"

namespace svx::stm32::hal
{

    class Stm32SystemHal final
    {
      public:
        constexpr Stm32SystemHal() noexcept = default;

        void initSystem() noexcept;
        void idleWait() noexcept;

        [[nodiscard]] constexpr bool isInitialized() const noexcept { return m_initialized; }

      private:
        bool m_initialized{ false };
        bool m_idling{ false };
    };

    static_assert(SystemHal<Stm32SystemHal>);

} // namespace svx::stm32::hal

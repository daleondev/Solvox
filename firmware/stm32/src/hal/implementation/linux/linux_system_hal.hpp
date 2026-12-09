#pragma once

#include "hal/hal_concepts.hpp"

#include <cstdint>

namespace svx::stm32::hal
{

    class LinuxSystemHal final
    {
      public:
        constexpr LinuxSystemHal() noexcept = default;

        void initSystem() noexcept;
        void idleWait() noexcept;

        [[nodiscard]] constexpr bool isInitialized() const noexcept { return m_initialized; }
        [[nodiscard]] constexpr std::uint32_t idleCycles() const noexcept { return m_idleCycles; }

      private:
        bool m_initialized{ false };
        std::uint32_t m_idleCycles{ 0U };
    };

    static_assert(SystemHal<LinuxSystemHal>);

} // namespace svx::stm32::hal

#pragma once

#include "app/version.hpp"
#include "hal/hal_concepts.hpp"
#include "osal/osal_concepts.hpp"

#include <cstdint>

namespace svx::stm32::app
{

    template<hal::HalBundle Hal, osal::OsalBundle Osal>
    class FirmwareRunner final
    {
      public:
        constexpr FirmwareRunner(Hal& hal, Osal& osal) noexcept
          : m_hal{ &hal }
          , m_osal{ &osal }
        {
        }

        [[nodiscard]] static constexpr FirmwareVersion version() noexcept { return firmwareVersion(); }

        [[nodiscard]] constexpr FirmwareVersion bootVersion() const noexcept { return m_bootVersion; }

        [[nodiscard]] constexpr std::uint32_t tickCountMs() const noexcept
        {
            return m_osal->scheduler().tickCountMs();
        }

        constexpr void run() noexcept
        {
            m_hal->system().initSystem();
            m_bootVersion = version();
            m_osal->scheduler().start();
            m_hal->system().idleWait();
        }

      private:
        Hal* m_hal{ nullptr };
        Osal* m_osal{ nullptr };
        FirmwareVersion m_bootVersion{};
    };

} // namespace svx::stm32::app

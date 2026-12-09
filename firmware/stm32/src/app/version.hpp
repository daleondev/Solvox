#pragma once

#include <cstdint>

namespace svx::stm32::app
{

    struct FirmwareVersion final
    {
        std::uint8_t major{ 0U };
        std::uint8_t minor{ 0U };
        std::uint16_t patch{ 0U };
    };

    [[nodiscard]] constexpr FirmwareVersion firmwareVersion() noexcept
    {
        return FirmwareVersion{ .major = 0U, .minor = 1U, .patch = 0U };
    }

} // namespace svx::stm32::app

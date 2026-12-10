#ifndef SVX_FIRMWARE_PROTOCOL_CRC16_HPP
#define SVX_FIRMWARE_PROTOCOL_CRC16_HPP

#include "svx/firmware/protocol/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace svx::firmware::protocol
{
    inline constexpr std::uint16_t CRC16_POLYNOMIAL{ 0x1021U };
    inline constexpr std::uint16_t CRC16_INITIAL_VALUE{ 0xFFFFU };

    [[nodiscard]] constexpr auto makeCrc16Table() noexcept -> std::array<std::uint16_t, CRC_TABLE_SIZE>
    {
        auto table{ std::array<std::uint16_t, CRC_TABLE_SIZE>{} };
        for (std::size_t index{ 0U }; index < table.size(); ++index) {
            auto value{ static_cast<std::uint16_t>(index << BITS_PER_CRC_TABLE_ENTRY) };
            for (std::size_t bit{ 0U }; bit < BITS_PER_CRC_TABLE_ENTRY; ++bit) {
                if ((value & CRC_HIGH_BIT) != 0U) {
                    value = static_cast<std::uint16_t>((value << 1U) ^ CRC16_POLYNOMIAL);
                }
                else {
                    value = static_cast<std::uint16_t>(value << 1U);
                }
            }
            table[index] = value;
        }
        return table;
    }

    inline constexpr auto CRC16_TABLE{ makeCrc16Table() };

    [[nodiscard]] constexpr auto crc16Ccitt(std::span<const std::uint8_t> data) noexcept -> std::uint16_t
    {
        auto crc{ CRC16_INITIAL_VALUE };
        for (const auto byte : data) {
            const auto tableIndex{ static_cast<std::size_t>((crc >> BYTE_BITS) ^ byte) };
            crc = static_cast<std::uint16_t>(static_cast<std::uint16_t>(crc << BYTE_BITS) ^
                                             CRC16_TABLE[tableIndex]);
        }
        return crc;
    }

    static_assert([]() constexpr {
        auto checkData{ std::array<std::uint8_t, CRC_CHECK_SIZE>{} };
        for (std::size_t index{ 0U }; index < checkData.size(); ++index) {
            checkData[index] = static_cast<std::uint8_t>(static_cast<std::uint8_t>('1') + index);
        }
        return crc16Ccitt(checkData) == CRC16_CHECK_VALUE;
    }());
} // namespace svx::firmware::protocol

#endif

#ifndef SVX_FIRMWARE_PROTOCOL_WIRE_HPP
#define SVX_FIRMWARE_PROTOCOL_WIRE_HPP

#include "svx/firmware/protocol/types.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

namespace svx::firmware::protocol
{
    [[nodiscard]] constexpr auto readU16(std::span<const std::uint8_t> data, std::size_t offset) noexcept
      -> std::uint16_t
    {
        return static_cast<std::uint16_t>(
          static_cast<std::uint16_t>(data[offset]) |
          static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[offset + 1U]) << BYTE_BITS));
    }

    constexpr void writeU16(std::span<std::uint8_t> data, std::size_t offset, std::uint16_t value) noexcept
    {
        data[offset] = static_cast<std::uint8_t>(value & BYTE_MASK);
        data[offset + 1U] = static_cast<std::uint8_t>((value >> BYTE_BITS) & BYTE_MASK);
    }

    [[nodiscard]] constexpr auto readU32(std::span<const std::uint8_t> data, std::size_t offset) noexcept
      -> std::uint32_t
    {
        return static_cast<std::uint32_t>(data[offset]) |
               (static_cast<std::uint32_t>(data[offset + 1U]) << BYTE_BITS) |
               (static_cast<std::uint32_t>(data[offset + 2U]) << (BYTE_BITS * 2U)) |
               (static_cast<std::uint32_t>(data[offset + 3U]) << (BYTE_BITS * 3U));
    }

    constexpr void writeU32(std::span<std::uint8_t> data, std::size_t offset, std::uint32_t value) noexcept
    {
        data[offset] = static_cast<std::uint8_t>(value & BYTE_MASK);
        data[offset + 1U] = static_cast<std::uint8_t>((value >> BYTE_BITS) & BYTE_MASK);
        data[offset + 2U] = static_cast<std::uint8_t>((value >> (BYTE_BITS * 2U)) & BYTE_MASK);
        data[offset + 3U] = static_cast<std::uint8_t>((value >> (BYTE_BITS * 3U)) & BYTE_MASK);
    }

    [[nodiscard]] constexpr auto readI16(std::span<const std::uint8_t> data, std::size_t offset) noexcept
      -> std::int16_t
    {
        return static_cast<std::int16_t>(readU16(data, offset));
    }

    constexpr void writeI16(std::span<std::uint8_t> data, std::size_t offset, std::int16_t value) noexcept
    {
        writeU16(data, offset, static_cast<std::uint16_t>(value));
    }

    [[nodiscard]] constexpr auto readI32(std::span<const std::uint8_t> data, std::size_t offset) noexcept
      -> std::int32_t
    {
        return std::bit_cast<std::int32_t>(readU32(data, offset));
    }

    constexpr void writeI32(std::span<std::uint8_t> data, std::size_t offset, std::int32_t value) noexcept
    {
        writeU32(data, offset, std::bit_cast<std::uint32_t>(value));
    }

    template<std::size_t Size>
    constexpr void writePrintableAscii(std::span<std::uint8_t> destination,
                                       std::size_t offset,
                                       const std::array<char, Size>& text) noexcept
    {
        for (std::size_t index{ 0U }; index < Size; ++index) {
            destination[offset + index] = static_cast<std::uint8_t>(static_cast<unsigned char>(text[index]));
        }
    }

    template<std::size_t Size>
    [[nodiscard]] constexpr auto readPrintableAscii(std::span<const std::uint8_t> source,
                                                    std::size_t offset,
                                                    std::array<char, Size>& text) noexcept -> bool
    {
        auto reachedNul{ false };
        for (std::size_t index{ 0U }; index < Size; ++index) {
            const auto byte{ source[offset + index] };
            if (byte == 0U) {
                reachedNul = true;
                text[index] = '\0';
                continue;
            }
            if (reachedNul || byte < PRINTABLE_ASCII_MIN || byte > PRINTABLE_ASCII_MAX) {
                return false;
            }
            text[index] = static_cast<char>(byte);
        }
        return true;
    }
} // namespace svx::firmware::protocol

#endif

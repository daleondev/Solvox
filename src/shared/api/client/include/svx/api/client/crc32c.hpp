#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

// NOLINTBEGIN(readability-identifier-naming,modernize-use-designated-initializers,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
// Castagnoli table values and reflected CRC state are part of the published wire contract.
namespace svx::api::client
{
    namespace detail
    {
        [[nodiscard]] constexpr std::array<std::uint32_t, 256> makeCrc32cTable() noexcept
        {
            std::array<std::uint32_t, 256> table{};
            for (std::size_t i{}; i < table.size(); ++i) {
                auto value{ static_cast<std::uint32_t>(i) };
                for (std::uint8_t bit{}; bit < 8U; ++bit) {
                    value = (value >> 1U) ^ ((value & 1U) != 0U ? 0x82F63B78U : 0U);
                }
                table[i] = value;
            }
            return table;
        }

        inline constexpr auto CRC32C_TABLE{ makeCrc32cTable() };
    } // namespace detail

    [[nodiscard]] constexpr std::uint32_t crc32cUpdate(std::uint32_t state,
                                                       const std::span<const std::byte> data) noexcept
    {
        for (const auto byte : data) {
            const auto index{ static_cast<std::size_t>((state ^ std::to_integer<std::uint8_t>(byte)) &
                                                       0xFFU) };
            state = (state >> 8U) ^ detail::CRC32C_TABLE[index];
        }
        return state;
    }

    [[nodiscard]] constexpr std::uint32_t crc32cFinalize(const std::uint32_t state) noexcept
    {
        return state ^ 0xFFFFFFFFU;
    }

    [[nodiscard]] constexpr std::uint32_t crc32cInit() noexcept { return 0xFFFFFFFFU; }

    [[nodiscard]] constexpr std::uint32_t crc32c(const std::span<const std::byte> data) noexcept
    {
        return crc32cFinalize(crc32cUpdate(crc32cInit(), data));
    }

    class Crc32c final
    {
      public:
        constexpr void update(const std::span<const std::byte> data) noexcept
        {
            state_ = crc32cUpdate(state_, data);
        }
        [[nodiscard]] constexpr std::uint32_t finalize() const noexcept { return crc32cFinalize(state_); }
        constexpr void reset() noexcept { state_ = crc32cInit(); }

      private:
        std::uint32_t state_{ crc32cInit() };
    };

    [[nodiscard]] constexpr std::uint32_t crc32cText(const std::string_view text) noexcept
    {
        auto state{ crc32cInit() };
        for (const char character : text) {
            const std::array<std::byte, 1> byte{ std::byte{ static_cast<unsigned char>(character) } };
            state = crc32cUpdate(state, byte);
        }
        return crc32cFinalize(state);
    }

    static_assert(crc32cText("123456789") == 0xE3069283U);
    static_assert(crc32cText("") == 0U);
} // namespace svx::api::client
// NOLINTEND(readability-identifier-naming,modernize-use-designated-initializers,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

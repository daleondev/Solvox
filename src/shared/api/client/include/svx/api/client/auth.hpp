#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

// NOLINTBEGIN(modernize-use-designated-initializers,readability-identifier-naming,custom-brace-initialization,bugprone-easily-swappable-parameters,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
// SHA-256 constants and cryptographic transcripts intentionally mirror the byte-level specification.
namespace svx::api::client
{
    using Sha256Digest = std::array<std::byte, 32>;
    using PairingSecret = std::array<std::byte, 16>;
    using AuthNonce = std::array<std::byte, 16>;

    namespace detail
    {
        inline constexpr std::array<std::uint32_t, 64> SHA256_K{
            0x428A2F98U, 0x71374491U, 0xB5C0FBCFU, 0xE9B5DBA5U, 0x3956C25BU, 0x59F111F1U, 0x923F82A4U,
            0xAB1C5ED5U, 0xD807AA98U, 0x12835B01U, 0x243185BEU, 0x550C7DC3U, 0x72BE5D74U, 0x80DEB1FEU,
            0x9BDC06A7U, 0xC19BF174U, 0xE49B69C1U, 0xEFBE4786U, 0x0FC19DC6U, 0x240CA1CCU, 0x2DE92C6FU,
            0x4A7484AAU, 0x5CB0A9DCU, 0x76F988DAU, 0x983E5152U, 0xA831C66DU, 0xB00327C8U, 0xBF597FC7U,
            0xC6E00BF3U, 0xD5A79147U, 0x06CA6351U, 0x14292967U, 0x27B70A85U, 0x2E1B2138U, 0x4D2C6DFCU,
            0x53380D13U, 0x650A7354U, 0x766A0ABBU, 0x81C2C92EU, 0x92722C85U, 0xA2BFE8A1U, 0xA81A664BU,
            0xC24B8B70U, 0xC76C51A3U, 0xD192E819U, 0xD6990624U, 0xF40E3585U, 0x106AA070U, 0x19A4C116U,
            0x1E376C08U, 0x2748774CU, 0x34B0BCB5U, 0x391C0CB3U, 0x4ED8AA4AU, 0x5B9CCA4FU, 0x682E6FF3U,
            0x748F82EEU, 0x78A5636FU, 0x84C87814U, 0x8CC70208U, 0x90BEFFFAU, 0xA4506CEBU, 0xBEF9A3F7U,
            0xC67178F2U,
        };

        [[nodiscard]] constexpr std::uint32_t rotateRight(const std::uint32_t value,
                                                          const std::uint8_t count) noexcept
        {
            return (value >> count) | (value << (32U - count));
        }

        [[nodiscard]] constexpr std::uint32_t readBe32(const std::span<const std::byte> bytes) noexcept
        {
            return (std::to_integer<std::uint32_t>(bytes[0]) << 24U) |
                   (std::to_integer<std::uint32_t>(bytes[1]) << 16U) |
                   (std::to_integer<std::uint32_t>(bytes[2]) << 8U) |
                   std::to_integer<std::uint32_t>(bytes[3]);
        }

        constexpr void writeBe32(const std::span<std::byte> output, const std::uint32_t value) noexcept
        {
            output[0] = std::byte{ static_cast<unsigned char>(value >> 24U) };
            output[1] = std::byte{ static_cast<unsigned char>(value >> 16U) };
            output[2] = std::byte{ static_cast<unsigned char>(value >> 8U) };
            output[3] = std::byte{ static_cast<unsigned char>(value) };
        }
    } // namespace detail

    class Sha256 final
    {
      public:
        constexpr void update(const std::span<const std::byte> data) noexcept
        {
            totalBytes_ += data.size();
            for (const auto byte : data) {
                block_[blockSize_++] = byte;
                if (blockSize_ == block_.size()) {
                    transform(block_);
                    blockSize_ = 0U;
                }
            }
        }

        [[nodiscard]] constexpr Sha256Digest finalize() noexcept
        {
            const auto bitLength{ totalBytes_ * 8U };
            block_[blockSize_++] = std::byte{ 0x80U };
            if (blockSize_ > 56U) {
                while (blockSize_ < 64U) {
                    block_[blockSize_++] = std::byte{};
                }
                transform(block_);
                blockSize_ = 0U;
            }
            while (blockSize_ < 56U) {
                block_[blockSize_++] = std::byte{};
            }
            for (std::size_t i{}; i < 8U; ++i) {
                block_[56U + i] = std::byte{ static_cast<unsigned char>(bitLength >> ((7U - i) * 8U)) };
            }
            transform(block_);

            Sha256Digest digest{};
            for (std::size_t i{}; i < state_.size(); ++i) {
                detail::writeBe32(std::span<std::byte>{ digest }.subspan(i * 4U, 4U), state_[i]);
            }
            return digest;
        }

      private:
        constexpr void transform(const std::span<const std::byte, 64> block) noexcept
        {
            std::array<std::uint32_t, 64> words{};
            for (std::size_t i{}; i < 16U; ++i) {
                words[i] = detail::readBe32(block.subspan(i * 4U, 4U));
            }
            for (std::size_t i{ 16U }; i < words.size(); ++i) {
                const auto s0{ detail::rotateRight(words[i - 15U], 7U) ^
                               detail::rotateRight(words[i - 15U], 18U) ^ (words[i - 15U] >> 3U) };
                const auto s1{ detail::rotateRight(words[i - 2U], 17U) ^
                               detail::rotateRight(words[i - 2U], 19U) ^ (words[i - 2U] >> 10U) };
                words[i] = words[i - 16U] + s0 + words[i - 7U] + s1;
            }
            auto a{ state_[0] };
            auto b{ state_[1] };
            auto c{ state_[2] };
            auto d{ state_[3] };
            auto e{ state_[4] };
            auto f{ state_[5] };
            auto g{ state_[6] };
            auto h{ state_[7] };
            for (std::size_t i{}; i < words.size(); ++i) {
                const auto sum1{ detail::rotateRight(e, 6U) ^ detail::rotateRight(e, 11U) ^
                                 detail::rotateRight(e, 25U) };
                const auto choice{ (e & f) ^ ((~e) & g) };
                const auto temp1{ h + sum1 + choice + detail::SHA256_K[i] + words[i] };
                const auto sum0{ detail::rotateRight(a, 2U) ^ detail::rotateRight(a, 13U) ^
                                 detail::rotateRight(a, 22U) };
                const auto majority{ (a & b) ^ (a & c) ^ (b & c) };
                const auto temp2{ sum0 + majority };
                h = g;
                g = f;
                f = e;
                e = d + temp1;
                d = c;
                c = b;
                b = a;
                a = temp1 + temp2;
            }
            state_[0] += a;
            state_[1] += b;
            state_[2] += c;
            state_[3] += d;
            state_[4] += e;
            state_[5] += f;
            state_[6] += g;
            state_[7] += h;
        }

        std::array<std::uint32_t, 8> state_{
            0x6A09E667U, 0xBB67AE85U, 0x3C6EF372U, 0xA54FF53AU,
            0x510E527FU, 0x9B05688CU, 0x1F83D9ABU, 0x5BE0CD19U,
        };
        std::array<std::byte, 64> block_{};
        std::size_t blockSize_{};
        std::uint64_t totalBytes_{};
    };

    [[nodiscard]] constexpr Sha256Digest sha256(const std::span<const std::byte> data) noexcept
    {
        Sha256 hash;
        hash.update(data);
        return hash.finalize();
    }

    [[nodiscard]] constexpr Sha256Digest hmacSha256(const std::span<const std::byte> key,
                                                    const std::span<const std::byte> message) noexcept
    {
        std::array<std::byte, 64> keyBlock{};
        if (key.size() <= keyBlock.size()) {
            for (std::size_t i{}; i < key.size(); ++i) {
                keyBlock[i] = key[i];
            }
        }
        else {
            const auto digest{ sha256(key) };
            for (std::size_t i{}; i < digest.size(); ++i) {
                keyBlock[i] = digest[i];
            }
        }
        std::array<std::byte, 64> innerPad{};
        std::array<std::byte, 64> outerPad{};
        for (std::size_t i{}; i < keyBlock.size(); ++i) {
            innerPad[i] = keyBlock[i] ^ std::byte{ 0x36U };
            outerPad[i] = keyBlock[i] ^ std::byte{ 0x5CU };
        }
        Sha256 inner;
        inner.update(innerPad);
        inner.update(message);
        const auto innerDigest{ inner.finalize() };
        Sha256 outer;
        outer.update(outerPad);
        outer.update(innerDigest);
        return outer.finalize();
    }

    [[nodiscard]] constexpr bool constantTimeEqual(const std::span<const std::byte> lhs,
                                                   const std::span<const std::byte> rhs) noexcept
    {
        if (lhs.size() != rhs.size()) {
            return false;
        }
        unsigned int difference{};
        for (std::size_t i{}; i < lhs.size(); ++i) {
            difference |= std::to_integer<unsigned int>(lhs[i] ^ rhs[i]);
        }
        return difference == 0U;
    }

    [[nodiscard]] constexpr Sha256Digest makeAuthHmac(const PairingSecret& secret,
                                                      const AuthNonce& serverNonce,
                                                      const AuthNonce& clientNonce,
                                                      const std::uint16_t clientMajor,
                                                      const std::uint16_t clientMinor,
                                                      const std::uint16_t serverMajor,
                                                      const std::uint16_t serverMinor) noexcept
    {
        constexpr std::array<std::byte, 12> prefix{ std::byte{ 'S' }, std::byte{ 'V' }, std::byte{ 'X' },
                                                    std::byte{ 'D' }, std::byte{ '-' }, std::byte{ 'A' },
                                                    std::byte{ 'U' }, std::byte{ 'T' }, std::byte{ 'H' },
                                                    std::byte{ '-' }, std::byte{ 'v' }, std::byte{ '1' } };
        std::array<std::byte, 52> transcript{};
        std::size_t position{};
        for (const auto byte : prefix) {
            transcript[position++] = byte;
        }
        for (const auto byte : serverNonce) {
            transcript[position++] = byte;
        }
        for (const auto byte : clientNonce) {
            transcript[position++] = byte;
        }
        const auto appendU16 = [&transcript, &position](const std::uint16_t value) constexpr noexcept {
            transcript[position++] = std::byte{ static_cast<unsigned char>(value) };
            transcript[position++] = std::byte{ static_cast<unsigned char>(value >> 8U) };
        };
        appendU16(clientMajor);
        appendU16(clientMinor);
        appendU16(serverMajor);
        appendU16(serverMinor);
        return hmacSha256(secret, transcript);
    }

    static_assert(constantTimeEqual(std::array<std::byte, 1>{ std::byte{ 1U } },
                                    std::array<std::byte, 1>{ std::byte{ 1U } }));
} // namespace svx::api::client
// NOLINTEND(modernize-use-designated-initializers,readability-identifier-naming,custom-brace-initialization,bugprone-easily-swappable-parameters,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

#pragma once

#include "svx/api/client/types.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

// NOLINTBEGIN(modernize-use-designated-initializers,readability-identifier-naming,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
// Header offsets and byte widths are normative rather than incidental implementation values.
namespace svx::api::client
{
    inline constexpr std::array<std::byte, 4> FRAME_MAGIC_BYTES{ std::byte{ 'S' },
                                                                 std::byte{ 'V' },
                                                                 std::byte{ 'X' },
                                                                 std::byte{ 'D' } };

    [[nodiscard]] constexpr std::uint16_t readU16LE(const std::span<const std::byte> bytes) noexcept
    {
        return static_cast<std::uint16_t>(
          std::to_integer<std::uint16_t>(bytes[0]) |
          (static_cast<std::uint16_t>(std::to_integer<std::uint16_t>(bytes[1])) << 8U));
    }

    [[nodiscard]] constexpr std::uint32_t readU32LE(const std::span<const std::byte> bytes) noexcept
    {
        return std::to_integer<std::uint32_t>(bytes[0]) | (std::to_integer<std::uint32_t>(bytes[1]) << 8U) |
               (std::to_integer<std::uint32_t>(bytes[2]) << 16U) |
               (std::to_integer<std::uint32_t>(bytes[3]) << 24U);
    }

    [[nodiscard]] constexpr std::uint64_t readU64LE(const std::span<const std::byte> bytes) noexcept
    {
        std::uint64_t value{};
        for (std::size_t i{}; i < 8U; ++i) {
            value |= static_cast<std::uint64_t>(std::to_integer<std::uint64_t>(bytes[i])) << (i * 8U);
        }
        return value;
    }

    [[nodiscard]] inline float readF32LE(const std::span<const std::byte> bytes) noexcept
    {
        static_assert(std::numeric_limits<float>::is_iec559);
        return std::bit_cast<float>(readU32LE(bytes));
    }

    constexpr void writeU16LE(const std::span<std::byte> bytes, const std::uint16_t value) noexcept
    {
        bytes[0] = std::byte{ static_cast<unsigned char>(value) };
        bytes[1] = std::byte{ static_cast<unsigned char>(value >> 8U) };
    }

    constexpr void writeU32LE(const std::span<std::byte> bytes, const std::uint32_t value) noexcept
    {
        for (std::size_t i{}; i < 4U; ++i) {
            bytes[i] = std::byte{ static_cast<unsigned char>(value >> (i * 8U)) };
        }
    }

    constexpr void writeU64LE(const std::span<std::byte> bytes, const std::uint64_t value) noexcept
    {
        for (std::size_t i{}; i < 8U; ++i) {
            bytes[i] = std::byte{ static_cast<unsigned char>(value >> (i * 8U)) };
        }
    }

    inline void writeF32LE(const std::span<std::byte> bytes, const float value) noexcept
    {
        static_assert(std::numeric_limits<float>::is_iec559);
        writeU32LE(bytes, std::bit_cast<std::uint32_t>(value));
    }

    class ByteWriter final
    {
      public:
        explicit constexpr ByteWriter(const std::span<std::byte> buffer) noexcept
          : buffer_{ buffer }
        {
        }

        [[nodiscard]] constexpr bool u8(const std::uint8_t value) noexcept
        {
            if (remaining() < 1U) {
                return false;
            }
            buffer_[position_++] = std::byte{ value };
            return true;
        }
        [[nodiscard]] constexpr bool u16(const std::uint16_t value) noexcept
        {
            if (remaining() < 2U) {
                return false;
            }
            writeU16LE(buffer_.subspan(position_, 2U), value);
            position_ += 2U;
            return true;
        }
        [[nodiscard]] constexpr bool u32(const std::uint32_t value) noexcept
        {
            if (remaining() < 4U) {
                return false;
            }
            writeU32LE(buffer_.subspan(position_, 4U), value);
            position_ += 4U;
            return true;
        }
        [[nodiscard]] constexpr bool u64(const std::uint64_t value) noexcept
        {
            if (remaining() < 8U) {
                return false;
            }
            writeU64LE(buffer_.subspan(position_, 8U), value);
            position_ += 8U;
            return true;
        }
        [[nodiscard]] bool f32(const float value) noexcept
        {
            if (remaining() < 4U) {
                return false;
            }
            writeF32LE(buffer_.subspan(position_, 4U), value);
            position_ += 4U;
            return true;
        }
        [[nodiscard]] constexpr bool bytes(const std::span<const std::byte> value) noexcept
        {
            if (remaining() < value.size()) {
                return false;
            }
            for (const auto byte : value) {
                buffer_[position_++] = byte;
            }
            return true;
        }
        [[nodiscard]] constexpr bool zeroes(const std::size_t count) noexcept
        {
            if (remaining() < count) {
                return false;
            }
            for (std::size_t i{}; i < count; ++i) {
                buffer_[position_++] = std::byte{};
            }
            return true;
        }
        [[nodiscard]] constexpr std::size_t position() const noexcept { return position_; }

      private:
        [[nodiscard]] constexpr std::size_t remaining() const noexcept { return buffer_.size() - position_; }
        std::span<std::byte> buffer_;
        std::size_t position_{};
    };

    class ByteReader final
    {
      public:
        explicit constexpr ByteReader(const std::span<const std::byte> buffer) noexcept
          : buffer_{ buffer }
        {
        }
        [[nodiscard]] constexpr bool u8(std::uint8_t& value) noexcept
        {
            if (remaining() < 1U) {
                return false;
            }
            value = std::to_integer<std::uint8_t>(buffer_[position_++]);
            return true;
        }
        [[nodiscard]] constexpr bool u16(std::uint16_t& value) noexcept
        {
            if (remaining() < 2U) {
                return false;
            }
            value = readU16LE(buffer_.subspan(position_, 2U));
            position_ += 2U;
            return true;
        }
        [[nodiscard]] constexpr bool u32(std::uint32_t& value) noexcept
        {
            if (remaining() < 4U) {
                return false;
            }
            value = readU32LE(buffer_.subspan(position_, 4U));
            position_ += 4U;
            return true;
        }
        [[nodiscard]] constexpr bool u64(std::uint64_t& value) noexcept
        {
            if (remaining() < 8U) {
                return false;
            }
            value = readU64LE(buffer_.subspan(position_, 8U));
            position_ += 8U;
            return true;
        }
        [[nodiscard]] bool f32(float& value) noexcept
        {
            if (remaining() < 4U) {
                return false;
            }
            value = readF32LE(buffer_.subspan(position_, 4U));
            position_ += 4U;
            return true;
        }
        [[nodiscard]] bool bytes(const std::span<std::byte> output) noexcept
        {
            if (remaining() < output.size()) {
                return false;
            }
            std::memcpy(output.data(), buffer_.data() + position_, output.size());
            position_ += output.size();
            return true;
        }
        [[nodiscard]] constexpr std::size_t position() const noexcept { return position_; }
        [[nodiscard]] constexpr std::size_t remaining() const noexcept { return buffer_.size() - position_; }

      private:
        std::span<const std::byte> buffer_;
        std::size_t position_{};
    };

    [[nodiscard]] inline bool encodeHeader(const FrameHeader& header,
                                           const std::span<std::byte> output) noexcept
    {
        if (output.size() < HEADER_SIZE) {
            return false;
        }
        std::memcpy(output.data(), header.magic.data(), 4U);
        writeU16LE(output.subspan(4U, 2U), header.versionMajor);
        writeU16LE(output.subspan(6U, 2U), header.versionMinor);
        writeU16LE(output.subspan(8U, 2U), static_cast<std::uint16_t>(header.msgType));
        writeU16LE(output.subspan(10U, 2U), header.flags);
        writeU32LE(output.subspan(12U, 4U), header.payloadLen);
        writeU32LE(output.subspan(16U, 4U), header.seq);
        writeU32LE(output.subspan(20U, 4U), header.crc32c);
        return true;
    }

    [[nodiscard]] inline bool decodeHeader(const std::span<const std::byte> input,
                                           FrameHeader& header) noexcept
    {
        if (input.size() < HEADER_SIZE) {
            return false;
        }
        std::memcpy(header.magic.data(), input.data(), 4U);
        header.versionMajor = readU16LE(input.subspan(4U, 2U));
        header.versionMinor = readU16LE(input.subspan(6U, 2U));
        header.msgType = static_cast<MessageType>(readU16LE(input.subspan(8U, 2U)));
        header.flags = readU16LE(input.subspan(10U, 2U));
        header.payloadLen = readU32LE(input.subspan(12U, 4U));
        header.seq = readU32LE(input.subspan(16U, 4U));
        header.crc32c = readU32LE(input.subspan(20U, 4U));
        return true;
    }

    [[nodiscard]] constexpr bool validMagic(const FrameHeader& header) noexcept
    {
        return header.magic == FRAME_MAGIC_BYTES;
    }

    [[nodiscard]] constexpr DecodeError validateHeaderPreAlloc(
      const FrameHeader& header,
      const std::size_t scratchPayloadCapacity = MAX_BULK_CHUNK_PAYLOAD_BYTES) noexcept
    {
        if (!validMagic(header)) {
            return DecodeError::InvalidMagic;
        }
        if (header.versionMajor != API_VERSION_MAJOR) {
            return DecodeError::IncompatibleVersion;
        }
        if (header.flags != 0U) {
            return DecodeError::InvalidFlags;
        }
        if (header.payloadLen > perTypeMaxPayload(header.msgType) ||
            header.payloadLen > scratchPayloadCapacity) {
            return DecodeError::ResourceLimit;
        }
        return DecodeError::None;
    }
} // namespace svx::api::client
// NOLINTEND(modernize-use-designated-initializers,readability-identifier-naming,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

#pragma once

#include "svx/api/client/crc32c.hpp"
#include "svx/api/client/messages.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>

// NOLINTBEGIN(modernize-use-designated-initializers,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
// Result aggregates and header fields are kept terse at this compact public boundary.
namespace svx::api::client
{
    enum class EncodeError : std::uint8_t
    {
        None,
        BufferTooSmall,
        InvalidPayload,
    };

    struct EncodeResult final
    {
        EncodeError error{ EncodeError::None };
        std::size_t bytesWritten{};
    };

    template<typename Message>
    concept MessagePayload = requires(const Message& message, std::span<std::byte> output) {
        { Message::TYPE } -> std::convertible_to<MessageType>;
        { encodePayload(message, output) } -> std::same_as<bool>;
    };

    template<MessagePayload Message>
    [[nodiscard]] EncodeResult encodeFrame(const Message& message,
                                           const std::uint32_t seq,
                                           const std::span<std::byte> output) noexcept
    {
        if (output.size() < HEADER_SIZE) {
            return { EncodeError::BufferTooSmall, 0U };
        }
        std::size_t payloadSize{ Message::WIRE_SIZE };
        if constexpr (std::same_as<Message, PreviewFrame> || std::same_as<Message, BulkChunk> ||
                      std::same_as<Message, BulkBegin>) {
            if constexpr (std::same_as<Message, PreviewFrame>) {
                payloadSize += message.jpegBytes.size();
            }
            else if constexpr (std::same_as<Message, BulkChunk>) {
                payloadSize += message.data.size();
            }
            else {
                payloadSize += message.metadata.size();
            }
        }
        if (payloadSize > perTypeMaxPayload(Message::TYPE)) {
            return { EncodeError::InvalidPayload, 0U };
        }
        if (output.size() < HEADER_SIZE + payloadSize) {
            return { EncodeError::BufferTooSmall, 0U };
        }
        if (!encodePayload(message, output.subspan(HEADER_SIZE, payloadSize))) {
            return { EncodeError::InvalidPayload, 0U };
        }
        const FrameHeader header{
            .magic = FRAME_MAGIC_BYTES,
            .versionMajor = API_VERSION_MAJOR,
            .versionMinor = API_VERSION_MINOR,
            .msgType = Message::TYPE,
            .flags = 0U,
            .payloadLen = static_cast<std::uint32_t>(payloadSize),
            .seq = seq,
            .crc32c = crc32c(output.subspan(HEADER_SIZE, payloadSize)),
        };
        if (!encodeHeader(header, output)) {
            return { EncodeError::BufferTooSmall, 0U };
        }
        return { EncodeError::None, HEADER_SIZE + payloadSize };
    }

    struct DecodeResult final
    {
        DecodeError error{ DecodeError::InvalidPayload };
        std::span<const std::byte> trailing{};
    };

    template<typename Message>
    [[nodiscard]] DecodeResult decodePayloadChecked(const std::span<const std::byte> payload,
                                                    Message& message) noexcept
    {
        if (!decodePayload(payload, message)) {
            return { DecodeError::InvalidPayload, {} };
        }
        return { DecodeError::None, payload.subspan(Message::WIRE_SIZE) };
    }

    [[nodiscard]] constexpr bool shouldNackIncomingType(const MessageType type) noexcept
    {
        return type != MessageType::Nack;
    }

    [[nodiscard]] constexpr Nack makeNack(const FrameHeader& rejected,
                                          const NackReason reason,
                                          const std::uint32_t detail = 0U) noexcept
    {
        return Nack{
            .reason = reason,
            .rejectedMsgType = static_cast<std::uint16_t>(rejected.msgType),
            .requestSeq = rejected.seq,
            .detail = detail,
        };
    }
} // namespace svx::api::client
// NOLINTEND(modernize-use-designated-initializers,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

#ifndef SVX_FIRMWARE_PROTOCOL_CODEC_HPP
#define SVX_FIRMWARE_PROTOCOL_CODEC_HPP

#include "svx/firmware/protocol/crc16.hpp"
#include "svx/firmware/protocol/messages.hpp"
#include "svx/firmware/protocol/types.hpp"
#include "svx/firmware/protocol/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace svx::firmware::protocol
{
    struct EncodeResult final
    {
        EncodeError error{ EncodeError::None };
        std::size_t bytesWritten{ 0U };
    };

    struct DecodeResult final
    {
        DecodeError error{ DecodeError::None };
        FrameHeader header{};
        DecodedMessage message{};
        std::uint16_t rawSeq{ 0U };
        std::uint8_t rawMsgType{ 0U };
    };

    [[nodiscard]] constexpr auto toNackReason(DecodeError error) noexcept -> std::optional<NackReason>
    {
        switch (error) {
            case DecodeError::BadMagic:
            case DecodeError::None:
            case DecodeError::NullBuffer:
            case DecodeError::TruncatedFrame:
            case DecodeError::OversizedFrame:
            case DecodeError::DuplicateSeq:
                return std::nullopt;
            case DecodeError::BadCrc:
                return NackReason::BadCrc;
            case DecodeError::UnsupportedVersion:
                return NackReason::UnsupportedVersion;
            case DecodeError::InvalidPayloadLength:
                return NackReason::BadLength;
            case DecodeError::WrongDirection:
            case DecodeError::UnknownMsgType:
                return NackReason::UnknownMessage;
            case DecodeError::InvalidFlags:
            case DecodeError::UnexpectedAckSeq:
            case DecodeError::NonZeroPadding:
            case DecodeError::InvalidPayloadValue:
                return NackReason::InvalidValue;
        }
        return std::nullopt;
    }

    [[nodiscard]] constexpr auto hasValidFrameFlags(FrameFlags flags, FrameDirection direction) noexcept
      -> bool
    {
        const auto rawFlags{ flagsValue(flags) };
        if ((rawFlags & static_cast<std::uint8_t>(~raw(FrameFlags::AllKnown))) != 0U) {
            return false;
        }
        return direction != FrameDirection::MasterToSlave || rawFlags == 0U;
    }

    [[nodiscard]] constexpr auto encodeFrameRaw(const FrameHeader& header,
                                                std::span<const std::uint8_t> payloadBytes,
                                                std::span<std::uint8_t> outFrame) noexcept -> EncodeResult
    {
        if (outFrame.data() == nullptr) {
            return EncodeResult{ .error = EncodeError::NullBuffer, .bytesWritten = 0U };
        }
        if (outFrame.size() != FRAME_MTU || payloadBytes.size() != header.payloadLength ||
            payloadBytes.size() > MAX_PAYLOAD_SIZE) {
            return EncodeResult{ .error = EncodeError::WrongBufferSize, .bytesWritten = 0U };
        }
        if (!isKnownMsgType(raw(header.msgType)) ||
            expectedPayloadLength(header.msgType) != payloadBytes.size() ||
            !hasValidFrameFlags(header.flags, directionFor(header.msgType)) ||
            (hasFlag(header.flags, FrameFlags::AckValid) && header.ackSeq == 0U) ||
            (!hasFlag(header.flags, FrameFlags::AckValid) && header.ackSeq != 0U)) {
            return EncodeResult{ .error = EncodeError::InvalidHeader, .bytesWritten = 0U };
        }

        for (std::size_t index{ 0U }; index < outFrame.size(); ++index) {
            outFrame[index] = 0U;
        }
        outFrame[FRAME_MAGIC_OFFSET] = MAGIC_S;
        outFrame[FRAME_MAGIC_OFFSET + 1U] = MAGIC_X;
        outFrame[FRAME_VERSION_OFFSET] = header.protocolVersion;
        outFrame[FRAME_MSG_TYPE_OFFSET] = raw(header.msgType);
        outFrame[FRAME_FLAGS_OFFSET] = flagsValue(header.flags);
        outFrame[FRAME_PAYLOAD_LENGTH_OFFSET] = static_cast<std::uint8_t>(payloadBytes.size());
        writeU16(outFrame, FRAME_SEQ_OFFSET, header.seq);
        writeU16(outFrame, FRAME_ACK_SEQ_OFFSET, header.ackSeq);
        for (std::size_t index{ 0U }; index < payloadBytes.size(); ++index) {
            outFrame[HEADER_SIZE + index] = payloadBytes[index];
        }
        const auto checksum{ crc16Ccitt(outFrame.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)) };
        writeU16(outFrame, HEADER_SIZE + MAX_PAYLOAD_SIZE, checksum);
        return EncodeResult{ .error = EncodeError::None, .bytesWritten = FRAME_MTU };
    }

    [[nodiscard]] constexpr auto encodeFrameRaw(const FrameHeader& header,
                                                std::span<const std::uint8_t> payloadBytes,
                                                std::uint8_t* outData,
                                                std::size_t outLength) noexcept -> EncodeResult
    {
        if (outData == nullptr) {
            return EncodeResult{ .error = EncodeError::NullBuffer, .bytesWritten = 0U };
        }
        return encodeFrameRaw(header, payloadBytes, std::span<std::uint8_t>{ outData, outLength });
    }

    template<typename TMessage>
    [[nodiscard]] constexpr auto encodeFrame(const FrameHeader& header,
                                             const TMessage& message,
                                             std::span<std::uint8_t> outFrame) noexcept -> EncodeResult
    {
        if (header.msgType != TMessage::MSG_TYPE || header.payloadLength != TMessage::WIRE_SIZE) {
            return EncodeResult{ .error = EncodeError::InvalidHeader, .bytesWritten = 0U };
        }

        auto payload{ std::array<std::uint8_t, MAX_PAYLOAD_SIZE>{} };
        if (!message.encodePayload(payload)) {
            return EncodeResult{ .error = EncodeError::InvalidPayload, .bytesWritten = 0U };
        }
        const auto sequenceIsValid{ (header.msgType == MsgType::Nop || header.msgType == MsgType::Idle)
                                      ? header.seq == 0U
                                      : header.seq != 0U };
        const auto idleIsValid{ header.msgType != MsgType::Idle ||
                                (header.flags == FrameFlags::None && header.ackSeq == 0U) };
        if (!sequenceIsValid || !idleIsValid) {
            return EncodeResult{ .error = EncodeError::InvalidHeader, .bytesWritten = 0U };
        }
        return encodeFrameRaw(
          header,
          std::span<const std::uint8_t>{ payload }.first(static_cast<std::size_t>(TMessage::WIRE_SIZE)),
          outFrame);
    }

    template<typename TMessage>
    [[nodiscard]] constexpr auto encodeFrame(const FrameHeader& header,
                                             const TMessage& message,
                                             std::uint8_t* outData,
                                             std::size_t outLength) noexcept -> EncodeResult
    {
        if (outData == nullptr) {
            return EncodeResult{ .error = EncodeError::NullBuffer, .bytesWritten = 0U };
        }
        return encodeFrame(header, message, std::span<std::uint8_t>{ outData, outLength });
    }

    template<typename TMessage>
    [[nodiscard]] constexpr auto decodePayloadAs(std::span<const std::uint8_t> payload,
                                                 DecodedMessage& message) noexcept -> bool
    {
        auto decoded{ TMessage{} };
        if (!TMessage::decodePayload(payload, decoded)) {
            return false;
        }
        message.set(decoded);
        return true;
    }

    [[nodiscard]] constexpr auto decodeMessagePayload(MsgType msgType,
                                                      std::span<const std::uint8_t> payload,
                                                      DecodedMessage& message) noexcept -> bool
    {
        switch (msgType) {
            case MsgType::Nop:
                return decodePayloadAs<NopMsg>(payload, message);
            case MsgType::Idle:
                return decodePayloadAs<IdleMsg>(payload, message);
            case MsgType::Ack:
                return decodePayloadAs<AckMsg>(payload, message);
            case MsgType::Nack:
                return decodePayloadAs<NackMsg>(payload, message);
            case MsgType::HandshakeReq:
                return decodePayloadAs<HandshakeReqMsg>(payload, message);
            case MsgType::HandshakeResp:
                return decodePayloadAs<HandshakeRespMsg>(payload, message);
            case MsgType::Heartbeat:
                return decodePayloadAs<HeartbeatMsg>(payload, message);
            case MsgType::HomeAll:
                return decodePayloadAs<HomeAllMsg>(payload, message);
            case MsgType::MoveTo:
                return decodePayloadAs<MoveToMsg>(payload, message);
            case MsgType::SetLed:
                return decodePayloadAs<SetLedMsg>(payload, message);
            case MsgType::EmergencyStop:
                return decodePayloadAs<EmergencyStopMsg>(payload, message);
            case MsgType::ClearFaults:
                return decodePayloadAs<ClearFaultsMsg>(payload, message);
            case MsgType::GetStatus:
                return decodePayloadAs<GetStatusMsg>(payload, message);
            case MsgType::MotionReady:
                return decodePayloadAs<MotionReadyMsg>(payload, message);
            case MsgType::StatusResp:
                return decodePayloadAs<StatusRespMsg>(payload, message);
            case MsgType::SetUiStatus:
                return decodePayloadAs<SetUiStatusMsg>(payload, message);
            case MsgType::SetPairingPrompt:
                return decodePayloadAs<SetPairingPromptMsg>(payload, message);
            case MsgType::UiEvent:
                return decodePayloadAs<UiEventMsg>(payload, message);
            case MsgType::ShutdownReq:
                return decodePayloadAs<ShutdownReqMsg>(payload, message);
            case MsgType::ShutdownAck:
                return decodePayloadAs<ShutdownAckMsg>(payload, message);
        }
        return false;
    }

    [[nodiscard]] constexpr auto hasZeroPayloadPadding(std::span<const std::uint8_t> frame,
                                                       std::uint8_t payloadLength) noexcept -> bool
    {
        for (std::size_t index{ HEADER_SIZE + payloadLength }; index < HEADER_SIZE + MAX_PAYLOAD_SIZE;
             ++index) {
            if (frame[index] != 0U) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] constexpr auto hasValidSequenceRole(const FrameHeader& header) noexcept -> bool
    {
        if (header.msgType == MsgType::Nop || header.msgType == MsgType::Idle) {
            return header.seq == 0U;
        }
        return header.seq != 0U;
    }

    [[nodiscard]] constexpr auto hasValidIdleFields(const FrameHeader& header) noexcept -> bool
    {
        if (header.msgType != MsgType::Idle) {
            return true;
        }
        return header.flags == FrameFlags::None && header.ackSeq == 0U;
    }

    [[nodiscard]] constexpr auto decodeFrame(std::span<const std::uint8_t> inFrame,
                                             FrameDirection expectedDirection) noexcept -> DecodeResult
    {
        auto result{ DecodeResult{} };
        if (inFrame.data() == nullptr) {
            result.error = DecodeError::NullBuffer;
            return result;
        }
        if (inFrame.size() < FRAME_MTU) {
            result.error = DecodeError::TruncatedFrame;
            return result;
        }
        if (inFrame.size() > FRAME_MTU) {
            result.error = DecodeError::OversizedFrame;
            return result;
        }
        if (inFrame[0U] != MAGIC_S || inFrame[1U] != MAGIC_X) {
            result.error = DecodeError::BadMagic;
            return result;
        }
        const auto wireChecksum{ readU16(inFrame, HEADER_SIZE + MAX_PAYLOAD_SIZE) };
        const auto computedChecksum{ crc16Ccitt(inFrame.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)) };
        if (wireChecksum != computedChecksum) {
            result.error = DecodeError::BadCrc;
            return result;
        }

        result.rawSeq = readU16(inFrame, FRAME_SEQ_OFFSET);
        result.rawMsgType = inFrame[FRAME_MSG_TYPE_OFFSET];
        result.header = FrameHeader{
            .protocolVersion = inFrame[FRAME_VERSION_OFFSET],
            .msgType = static_cast<MsgType>(inFrame[FRAME_MSG_TYPE_OFFSET]),
            .flags = static_cast<FrameFlags>(inFrame[FRAME_FLAGS_OFFSET]),
            .seq = result.rawSeq,
            .ackSeq = readU16(inFrame, FRAME_ACK_SEQ_OFFSET),
            .payloadLength = inFrame[FRAME_PAYLOAD_LENGTH_OFFSET],
        };
        if (result.header.protocolVersion != PROTOCOL_VERSION) {
            result.error = DecodeError::UnsupportedVersion;
            return result;
        }
        if (!hasValidFrameFlags(result.header.flags, expectedDirection)) {
            result.error = DecodeError::InvalidFlags;
            return result;
        }
        if (hasFlag(result.header.flags, FrameFlags::AckValid) && result.header.ackSeq == 0U) {
            result.error = DecodeError::InvalidFlags;
            return result;
        }
        if (!hasFlag(result.header.flags, FrameFlags::AckValid) && result.header.ackSeq != 0U) {
            result.error = DecodeError::UnexpectedAckSeq;
            return result;
        }
        if (result.header.payloadLength > MAX_PAYLOAD_SIZE) {
            result.error = DecodeError::InvalidPayloadLength;
            return result;
        }
        if (!isKnownMsgType(result.rawMsgType)) {
            result.error = DecodeError::UnknownMsgType;
            return result;
        }
        if (directionFor(result.header.msgType) != expectedDirection) {
            result.error = DecodeError::WrongDirection;
            return result;
        }
        if (static_cast<std::size_t>(result.header.payloadLength) !=
            expectedPayloadLength(result.header.msgType)) {
            result.error = DecodeError::InvalidPayloadLength;
            return result;
        }
        if (!hasZeroPayloadPadding(inFrame, result.header.payloadLength)) {
            result.error = DecodeError::NonZeroPadding;
            return result;
        }

        if (!hasValidSequenceRole(result.header) || !hasValidIdleFields(result.header)) {
            result.message.reset();
            result.error = DecodeError::InvalidPayloadValue;
            return result;
        }
        const auto payload{ inFrame.subspan(HEADER_SIZE, result.header.payloadLength) };
        if (!decodeMessagePayload(result.header.msgType, payload, result.message)) {
            result.message.reset();
            result.error = DecodeError::InvalidPayloadValue;
            return result;
        }
        if (result.header.msgType == MsgType::HandshakeReq &&
            result.message.as<HandshakeReqMsg>()->protocolVersion != PROTOCOL_VERSION) {
            result.message.reset();
            result.error = DecodeError::UnsupportedVersion;
            return result;
        }
        return result;
    }

    [[nodiscard]] constexpr auto decodeFrameRaw(const std::uint8_t* inData,
                                                std::size_t inLength,
                                                FrameDirection expectedDirection) noexcept -> DecodeResult
    {
        if (inData == nullptr) {
            auto result{ DecodeResult{} };
            result.error = DecodeError::NullBuffer;
            return result;
        }
        return decodeFrame(std::span<const std::uint8_t>{ inData, inLength }, expectedDirection);
    }
} // namespace svx::firmware::protocol

#endif

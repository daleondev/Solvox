#ifndef SVX_FIRMWARE_PROTOCOL_SLAVE_STAGING_HPP
#define SVX_FIRMWARE_PROTOCOL_SLAVE_STAGING_HPP

#include "svx/firmware/protocol/codec.hpp"
#include "svx/firmware/protocol/messages.hpp"
#include "svx/firmware/protocol/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace svx::firmware::protocol
{
    template<typename TMessage>
    [[nodiscard]] constexpr auto isAsyncSlaveMessage() noexcept -> bool
    {
        return std::is_same_v<TMessage, MotionReadyMsg> || std::is_same_v<TMessage, UiEventMsg> ||
               std::is_same_v<TMessage, ShutdownReqMsg> || std::is_same_v<TMessage, StatusRespMsg>;
    }

    template<typename TMessage>
    [[nodiscard]] constexpr auto isCommandReplyMessage() noexcept -> bool
    {
        return std::is_same_v<TMessage, AckMsg> || std::is_same_v<TMessage, NackMsg> ||
               std::is_same_v<TMessage, HandshakeRespMsg> || std::is_same_v<TMessage, StatusRespMsg>;
    }

    /// Threading contract: call mutating methods from one SPI task context. Producers in ISRs or
    /// other threads must hand requests to that task through an SPSC/atomic handoff or task
    /// notification; this class deliberately provides no locking.
    ///
    /// `m_armedFrame` is immutable once published through `currentTxFrame()` until CS rises and
    /// `onTransferComplete()` consumes it. If an Idle frame is replaced after being armed, the
    /// caller must re-arm DMA while CS is high or copy `currentTxFrame()` into a separate DMA
    /// buffer. Replies use a dedicated one-slot pending buffer and never share capacity with
    /// asynchronous events. Every valid non-Nop command must be followed by `stageCommandReply()`
    /// before the next transfer can safely proceed.
    template<std::size_t AsyncQueueCapacity = 4U>
    class SlaveStaging final
    {
        static_assert(AsyncQueueCapacity > 0U);

      public:
        constexpr SlaveStaging() noexcept
          : m_armedFrame{ makeIdleFrame() }
        {
        }

        [[nodiscard]] constexpr auto dataReady() const noexcept -> bool { return !isIdleFrame(m_armedFrame); }

        [[nodiscard]] constexpr auto currentTxFrame() const noexcept -> const FrameBuffer&
        {
            return m_armedFrame;
        }

        [[nodiscard]] constexpr auto queuedAsyncCount() const noexcept -> std::size_t { return m_queueCount; }

        [[nodiscard]] constexpr auto hasPendingReply() const noexcept -> bool { return m_pendingReplyValid; }

        template<typename TMessage>
        [[nodiscard]] constexpr auto enqueueAsync(const TMessage& message) noexcept -> bool
        {
            static_assert(isAsyncSlaveMessage<TMessage>());
            auto frame{ FrameBuffer{} };
            if (!encodeSlaveFrame(message, FrameFlags::None, 0U, frame)) {
                return false;
            }
            if (!pushBack(frame)) {
                return false;
            }
            armNextFrameIfIdle();
            return true;
        }

        template<typename TMessage>
        [[nodiscard]] constexpr auto stageCommandReply(std::uint16_t ackSeq, const TMessage& reply) noexcept
          -> bool
        {
            static_assert(isCommandReplyMessage<TMessage>());
            if (ackSeq == 0U || !m_awaitingReply || !m_hasLastMasterSeq || ackSeq != m_lastMasterSeq ||
                m_pendingReplyValid) {
                return false;
            }
            auto frame{ FrameBuffer{} };
            if (!encodeSlaveFrame(reply, FrameFlags::AckValid, ackSeq, frame)) {
                return false;
            }
            m_pendingReplyFrame = frame;
            m_pendingReplyValid = true;
            m_awaitingReply = false;
            m_lastReplyAckSeq = ackSeq;
            m_lastReplyFrame = frame;
            m_hasLastReply = true;
            armNextFrameIfIdle();
            return true;
        }

        [[nodiscard]] constexpr auto onTransferComplete(std::span<const std::uint8_t, FRAME_MTU> mosiRx,
                                                        FrameBuffer& clockedOutMiso) noexcept -> DecodeResult
        {
            for (std::size_t index{ 0U }; index < FRAME_MTU; ++index) {
                clockedOutMiso[index] = m_armedFrame[index];
            }
            m_armedFrame = makeIdleFrame();

            auto decoded{ decodeFrame(mosiRx, FrameDirection::MasterToSlave) };
            if (decoded.error == DecodeError::BadMagic) {
                armNextFrameIfIdle();
                return decoded;
            }
            if (decoded.error == DecodeError::BadCrc) {
                stageAutomaticNack(decoded.error, NackContext{});
                armNextFrameIfIdle();
                return decoded;
            }
            if (decoded.error != DecodeError::None) {
                if (decoded.error != DecodeError::NullBuffer &&
                    decoded.error != DecodeError::TruncatedFrame &&
                    decoded.error != DecodeError::OversizedFrame) {
                    stageAutomaticNack(decoded.error,
                                       NackContext{
                                         .ackSeq = decoded.rawSeq,
                                         .rejectedMsgType = decoded.rawMsgType,
                                       });
                }
                armNextFrameIfIdle();
                return decoded;
            }
            if (decoded.header.msgType == MsgType::Nop) {
                armNextFrameIfIdle();
                return decoded;
            }

            if (decoded.header.msgType == MsgType::HandshakeReq) {
                resetSession();
            }
            else if (m_hasLastMasterSeq && m_lastMasterSeq == decoded.header.seq) {
                if (m_hasLastReply && m_lastReplyAckSeq == decoded.header.seq) {
                    if (!m_pendingReplyValid) {
                        (void)queueLastReply();
                    }
                }
                else {
                    m_awaitingReply = true;
                }
                armNextFrameIfIdle();
                decoded.error = DecodeError::DuplicateSeq;
                return decoded;
            }
            m_lastMasterSeq = decoded.header.seq;
            m_hasLastMasterSeq = true;
            m_awaitingReply = true;
            return decoded;
        }

        constexpr void resetSession() noexcept
        {
            m_awaitingReply = false;
            m_pendingReplyFrame = {};
            m_pendingReplyValid = false;
            m_lastMasterSeq = 0U;
            m_hasLastMasterSeq = false;
            m_lastReplyAckSeq = 0U;
            m_lastReplyFrame = {};
            m_hasLastReply = false;
        }

        [[nodiscard]] constexpr auto onTransferComplete(const std::uint8_t* mosiData,
                                                        std::size_t mosiLength,
                                                        FrameBuffer& clockedOutMiso) noexcept -> DecodeResult
        {
            if (mosiData == nullptr || mosiLength != FRAME_MTU) {
                return decodeFrameRaw(mosiData, mosiLength, FrameDirection::MasterToSlave);
            }
            return onTransferComplete(std::span<const std::uint8_t, FRAME_MTU>{ mosiData, FRAME_MTU },
                                      clockedOutMiso);
        }

      private:
        [[nodiscard]] static constexpr auto isIdleFrame(const FrameBuffer& frame) noexcept -> bool
        {
            return frame[FRAME_MSG_TYPE_OFFSET] == raw(MsgType::Idle) && frame[FRAME_FLAGS_OFFSET] == 0U &&
                   readU16(frame, FRAME_SEQ_OFFSET) == 0U;
        }

        [[nodiscard]] static constexpr auto makeIdleFrame() noexcept -> FrameBuffer
        {
            auto frame{ FrameBuffer{} };
            const auto header{ FrameHeader{
              .protocolVersion = PROTOCOL_VERSION,
              .msgType = MsgType::Idle,
              .flags = FrameFlags::None,
              .seq = 0U,
              .ackSeq = 0U,
              .payloadLength = 0U,
            } };
            (void)encodeFrame(header, IdleMsg{}, frame);
            return frame;
        }

        template<typename TMessage>
        [[nodiscard]] constexpr auto encodeSlaveFrame(const TMessage& message,
                                                      FrameFlags flags,
                                                      std::uint16_t ackSeq,
                                                      FrameBuffer& frame) noexcept -> bool
        {
            const auto header{ FrameHeader{
              .protocolVersion = PROTOCOL_VERSION,
              .msgType = TMessage::MSG_TYPE,
              .flags = flags,
              .seq = m_nextSlaveSeq,
              .ackSeq = ackSeq,
              .payloadLength = TMessage::WIRE_SIZE,
            } };
            if (encodeFrame(header, message, frame).error != EncodeError::None) {
                return false;
            }
            m_nextSlaveSeq = nextSeq(m_nextSlaveSeq);
            return true;
        }

        [[nodiscard]] constexpr auto queueIndex(std::size_t logicalIndex) const noexcept -> std::size_t
        {
            return (m_queueHead + logicalIndex) % AsyncQueueCapacity;
        }

        [[nodiscard]] constexpr auto pushBack(const FrameBuffer& frame) noexcept -> bool
        {
            if (m_queueCount == AsyncQueueCapacity) {
                return false;
            }
            m_asyncQueue[queueIndex(m_queueCount)] = frame;
            ++m_queueCount;
            return true;
        }

        [[nodiscard]] constexpr auto popFront(FrameBuffer& frame) noexcept -> bool
        {
            if (m_queueCount == 0U) {
                return false;
            }
            frame = m_asyncQueue[m_queueHead];
            m_queueHead = (m_queueHead + 1U) % AsyncQueueCapacity;
            --m_queueCount;
            return true;
        }

        constexpr void armNextFrameIfIdle() noexcept
        {
            if (!isIdleFrame(m_armedFrame)) {
                return;
            }
            if (m_awaitingReply) {
                return;
            }
            if (m_pendingReplyValid) {
                m_armedFrame = m_pendingReplyFrame;
                m_pendingReplyValid = false;
            }
            else {
                auto next{ FrameBuffer{} };
                if (!popFront(next)) {
                    return;
                }
                m_armedFrame = next;
            }
            stampPendingEvent();
        }

        constexpr void stampPendingEvent() noexcept
        {
            if (isIdleFrame(m_armedFrame)) {
                return;
            }
            auto flags{ static_cast<std::uint8_t>(m_armedFrame[FRAME_FLAGS_OFFSET]) };
            if (m_pendingReplyValid || m_queueCount != 0U) {
                flags = static_cast<std::uint8_t>(flags | raw(FrameFlags::PendingEvent));
            }
            else {
                flags = static_cast<std::uint8_t>(flags &
                                                  static_cast<std::uint8_t>(~raw(FrameFlags::PendingEvent)));
            }
            m_armedFrame[FRAME_FLAGS_OFFSET] = flags;
            writeU16(m_armedFrame,
                     HEADER_SIZE + MAX_PAYLOAD_SIZE,
                     crc16Ccitt(
                       std::span<const std::uint8_t>{ m_armedFrame }.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)));
        }

        [[nodiscard]] constexpr auto queueLastReply() noexcept -> bool
        {
            if (m_pendingReplyValid || !m_hasLastReply) {
                return false;
            }
            m_pendingReplyFrame = m_lastReplyFrame;
            m_pendingReplyValid = true;
            return true;
        }

        struct NackContext final
        {
            std::uint16_t ackSeq{ 0U };
            std::uint8_t rejectedMsgType{ 0U };
        };

        constexpr void stageAutomaticNack(DecodeError error, NackContext context) noexcept
        {
            if (m_awaitingReply || m_pendingReplyValid) {
                return;
            }
            const auto reason{ toNackReason(error) };
            if (!reason.has_value()) {
                return;
            }
            auto nackFlags{ FrameFlags::None };
            if (error != DecodeError::BadCrc && context.ackSeq != 0U) {
                nackFlags = FrameFlags::AckValid;
            }
            if (error == DecodeError::BadCrc) {
                context.ackSeq = 0U;
                context.rejectedMsgType = 0U;
            }
            const auto nack{ NackMsg{
              .reason = *reason,
              .rejectedMsgType = context.rejectedMsgType,
              .detail = error == DecodeError::UnsupportedVersion
                          ? static_cast<std::uint16_t>(PROTOCOL_VERSION)
                          : std::uint16_t{ 0U },
            } };
            auto frame{ FrameBuffer{} };
            if (encodeSlaveFrame(nack, nackFlags, context.ackSeq, frame)) {
                m_pendingReplyFrame = frame;
                m_pendingReplyValid = true;
            }
        }

        FrameBuffer m_armedFrame{};
        FrameBuffer m_pendingReplyFrame{};
        bool m_pendingReplyValid{ false };
        std::array<FrameBuffer, AsyncQueueCapacity> m_asyncQueue{};
        std::size_t m_queueHead{ 0U };
        std::size_t m_queueCount{ 0U };
        std::uint16_t m_nextSlaveSeq{ 1U };
        std::uint16_t m_lastMasterSeq{ 0U };
        bool m_hasLastMasterSeq{ false };
        std::uint16_t m_lastReplyAckSeq{ 0U };
        bool m_hasLastReply{ false };
        FrameBuffer m_lastReplyFrame{};
        bool m_awaitingReply{ false };
    };

    template<std::size_t AsyncQueueCapacity = 4U>
    using SlaveChannel = SlaveStaging<AsyncQueueCapacity>;
} // namespace svx::firmware::protocol

#endif

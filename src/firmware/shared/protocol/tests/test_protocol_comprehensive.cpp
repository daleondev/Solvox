#include <svx/firmware/protocol/protocol.hpp>

#include <gtest/gtest.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>
#include <optional>
#include <span>

namespace
{
    inline thread_local bool gCountHeapAllocations{ false };
    inline std::atomic<std::size_t> gHeapAllocationCount{ 0U };

    class HeapAllocationGuard final
    {
      public:
        HeapAllocationGuard() noexcept
        {
            gHeapAllocationCount.store(0U);
            gCountHeapAllocations = true;
        }
        ~HeapAllocationGuard() { gCountHeapAllocations = false; }
        [[nodiscard]] static auto count() noexcept -> std::size_t { return gHeapAllocationCount.load(); }
    };
} // namespace

void* operator new(std::size_t size)
{
    if (gCountHeapAllocations) {
        gHeapAllocationCount.fetch_add(1U);
    }
    auto* memory{ std::malloc(size) }; // NOLINT(cppcoreguidelines-no-malloc) -- Allocation guard
    if (memory == nullptr) {
        throw std::bad_alloc{};
    }
    return memory;
}

void* operator new[](std::size_t size)
{
    if (gCountHeapAllocations) {
        gHeapAllocationCount.fetch_add(1U);
    }
    auto* memory{ std::malloc(size) }; // NOLINT(cppcoreguidelines-no-malloc) -- Allocation guard
    if (memory == nullptr) {
        throw std::bad_alloc{};
    }
    return memory;
}

void operator delete(void* memory) noexcept
{
    std::free(memory); // NOLINT(cppcoreguidelines-no-malloc) -- Allocation guard
}

void operator delete[](void* memory) noexcept
{
    std::free(memory); // NOLINT(cppcoreguidelines-no-malloc) -- Allocation guard
}

void operator delete(void* memory, std::size_t /*unused*/) noexcept
{
    std::free(memory); // NOLINT(cppcoreguidelines-no-malloc) -- Allocation guard
}

void operator delete[](void* memory, std::size_t /*unused*/) noexcept
{
    std::free(memory); // NOLINT(cppcoreguidelines-no-malloc) -- Allocation guard
}

namespace
{
    using namespace svx::firmware::protocol;

    template<typename TMessage>
    void expectRoundTrip(const TMessage& message)
    {
        const auto direction{ directionFor(TMessage::MSG_TYPE) };
        const auto seq{ (TMessage::MSG_TYPE == MsgType::Nop || TMessage::MSG_TYPE == MsgType::Idle)
                          ? std::uint16_t{ 0U }
                          : std::uint16_t{ 65535U } };
        const auto flags{ direction == FrameDirection::SlaveToMaster && TMessage::MSG_TYPE != MsgType::Idle
                            ? FrameFlags::AckValid
                            : FrameFlags::None };
        const auto ackSeq{ hasFlag(flags, FrameFlags::AckValid) ? std::uint16_t{ 65535U }
                                                                : std::uint16_t{ 0U } };
        const auto header{ FrameHeader{
          .protocolVersion = PROTOCOL_VERSION,
          .msgType = TMessage::MSG_TYPE,
          .flags = flags,
          .seq = seq,
          .ackSeq = ackSeq,
          .payloadLength = TMessage::WIRE_SIZE,
        } };
        auto frame{ FrameBuffer{} };
        const auto encoded{ encodeFrame(header, message, frame) };
        ASSERT_EQ(encoded.error, EncodeError::None);
        const auto decoded{ decodeFrame(frame, direction) };
        ASSERT_EQ(decoded.error, DecodeError::None);
        const auto decodedMessage{ decoded.message.template as<TMessage>() };
        ASSERT_NE(decodedMessage, nullptr);
        EXPECT_EQ(*decodedMessage, message);
    }

    template<typename TMessage>
    void expectAllSingleBitMutationsReject(const TMessage& message, std::size_t& mutationCount)
    {
        const auto direction{ directionFor(TMessage::MSG_TYPE) };
        const auto seq{ (TMessage::MSG_TYPE == MsgType::Nop || TMessage::MSG_TYPE == MsgType::Idle)
                          ? std::uint16_t{ 0U }
                          : std::uint16_t{ 123U } };
        const auto flags{ direction == FrameDirection::SlaveToMaster && TMessage::MSG_TYPE != MsgType::Idle
                            ? FrameFlags::AckValid
                            : FrameFlags::None };
        const auto ackSeq{ hasFlag(flags, FrameFlags::AckValid) ? std::uint16_t{ 456U }
                                                                : std::uint16_t{ 0U } };
        auto frame{ FrameBuffer{} };
        const auto encoded{ encodeFrame(
          FrameHeader{
            .protocolVersion = PROTOCOL_VERSION,
            .msgType = TMessage::MSG_TYPE,
            .flags = flags,
            .seq = seq,
            .ackSeq = ackSeq,
            .payloadLength = TMessage::WIRE_SIZE,
          },
          message,
          frame) };
        ASSERT_EQ(encoded.error, EncodeError::None);

        for (std::size_t byteIndex{ 0U }; byteIndex < FRAME_MTU; ++byteIndex) {
            for (std::uint8_t bitIndex{ 0U }; bitIndex < 8U; ++bitIndex) {
                auto mutated{ frame };
                mutated[byteIndex] =
                  static_cast<std::uint8_t>(mutated[byteIndex] ^ static_cast<std::uint8_t>(1U << bitIndex));
                const auto expectedError{ byteIndex < 2U ? DecodeError::BadMagic : DecodeError::BadCrc };
                EXPECT_EQ(decodeFrame(mutated, direction).error, expectedError);
                ++mutationCount;
            }
        }
    }

    template<std::size_t Size>
    void fillPrintable(std::array<char, Size>& text, char fill)
    {
        for (std::size_t index{ 0U }; index < Size; ++index) {
            text[index] = fill;
        }
    }

    template<std::size_t Size>
    void fillPadded(std::array<char, Size>& text, const char* value)
    {
        text = {};
        for (std::size_t index{ 0U }; value[index] != '\0' && index < Size; ++index) {
            text[index] = value[index];
        }
    }

    void recomputeCrc(FrameBuffer& frame)
    {
        writeU16(frame,
                 HEADER_SIZE + MAX_PAYLOAD_SIZE,
                 crc16Ccitt(std::span<const std::uint8_t>{ frame }.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)));
    }

    FrameBuffer frameForTest(MsgType msgType,
                             FrameDirection direction,
                             std::uint16_t seq = 1U,
                             FrameFlags flags = FrameFlags::None,
                             std::uint16_t ackSeq = 0U)
    {
        auto frame{ FrameBuffer{} };
        const auto payloadLength{ static_cast<std::uint8_t>(expectedPayloadLength(msgType)) };
        auto payload{ std::array<std::uint8_t, MAX_PAYLOAD_SIZE>{} };
        for (std::size_t index{ 0U }; index < payloadLength; ++index) {
            payload[index] = 0U;
        }
        const auto header{ FrameHeader{
          .protocolVersion = PROTOCOL_VERSION,
          .msgType = msgType,
          .flags = flags,
          .seq = seq,
          .ackSeq = ackSeq,
          .payloadLength = payloadLength,
        } };
        const auto encoded{ encodeFrameRaw(
          header, std::span<const std::uint8_t>{ payload }.first(payloadLength), frame) };
        EXPECT_EQ(encoded.error, EncodeError::None);
        (void)direction;
        return frame;
    }

    [[nodiscard]] constexpr auto crc16CcittBitwise(std::span<const std::uint8_t> data) noexcept
      -> std::uint16_t
    {
        auto crc{ std::uint16_t{ CRC16_INITIAL_VALUE } };
        for (const auto byte : data) {
            crc = static_cast<std::uint16_t>(crc ^ static_cast<std::uint16_t>(byte << 8U));
            for (std::size_t bit{ 0U }; bit < 8U; ++bit) {
                if ((crc & 0x8000U) != 0U) {
                    crc = static_cast<std::uint16_t>((crc << 1U) ^ CRC16_POLYNOMIAL);
                }
                else {
                    crc = static_cast<std::uint16_t>(crc << 1U);
                }
            }
        }
        return crc;
    }
} // namespace

TEST(FirmwareProtocolComprehensive, Crc16CcittFalseCheckValues)
{
    auto checkData{ std::array<std::uint8_t, 9U>{} };
    for (std::size_t index{ 0U }; index < checkData.size(); ++index) {
        checkData[index] = static_cast<std::uint8_t>(0x31U + index);
    }
    EXPECT_EQ(crc16Ccitt(checkData), 0x29B1U);
    EXPECT_EQ(crc16CcittBitwise(checkData), 0x29B1U);
    EXPECT_EQ(crc16Ccitt(std::span<const std::uint8_t>{}), 0xFFFFU);
    EXPECT_EQ(crc16CcittBitwise(std::span<const std::uint8_t>{}), 0xFFFFU);

    auto original{ std::array<std::uint8_t, 64U>{} };
    for (std::size_t index{ 0U }; index < original.size(); ++index) {
        original[index] = static_cast<std::uint8_t>(index * 5U);
    }
    const auto checksum{ crc16Ccitt(original) };
    for (std::size_t index{ 0U }; index < original.size(); ++index) {
        auto corrupted{ original };
        corrupted[index] ^= 0x01U;
        EXPECT_NE(crc16Ccitt(corrupted), checksum);
    }
    for (std::size_t burstLength{ 1U }; burstLength <= 16U; ++burstLength) {
        auto corrupted{ original };
        for (std::size_t index{ 0U }; index < burstLength; ++index) {
            corrupted[index] ^= static_cast<std::uint8_t>(1U << (index % 8U));
        }
        EXPECT_NE(crc16Ccitt(corrupted), checksum);
    }

    auto prngState{ std::uint32_t{ 0x5A17C0DEU } };
    for (std::uint32_t iteration{ 0U }; iteration < 10000U; ++iteration) {
        auto randomBytes{ std::array<std::uint8_t, 64U>{} };
        for (auto& byte : randomBytes) {
            prngState ^= prngState << 13U;
            prngState ^= prngState >> 17U;
            prngState ^= prngState << 5U;
            byte = static_cast<std::uint8_t>(prngState);
        }
        EXPECT_EQ(crc16CcittBitwise(randomBytes), crc16Ccitt(randomBytes));
    }
}

TEST(FirmwareProtocolComprehensive, AllTwentyMessageTypesRejectAllSingleBitMutations)
{
    auto mutationCount{ std::size_t{ 0U } };
    expectAllSingleBitMutationsReject(NopMsg{}, mutationCount);
    expectAllSingleBitMutationsReject(IdleMsg{}, mutationCount);
    expectAllSingleBitMutationsReject(
      AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Settling }, mutationCount);
    expectAllSingleBitMutationsReject(NackMsg{ .reason = NackReason::UnsupportedVersion,
                                               .rejectedMsgType = raw(MsgType::HandshakeReq),
                                               .detail = 1U },
                                      mutationCount);
    expectAllSingleBitMutationsReject(
      HandshakeReqMsg{ .protocolVersion = PROTOCOL_VERSION,
                       .hostCapabilities = HostCapabilities::CanDisplayPairingPrompt,
                       .sessionFlags = 0U,
                       .reserved = 0U },
      mutationCount);
    expectAllSingleBitMutationsReject(HandshakeRespMsg{ .protocolVersion = PROTOCOL_VERSION,
                                                        .capabilities = McuCapabilities::AllKnown,
                                                        .fwMajor = 1U,
                                                        .fwMinor = 2U,
                                                        .fwPatch = 3U,
                                                        .systemState = SystemState::Idle,
                                                        .reserved = 0U,
                                                        .faultFlags = FaultFlags::None,
                                                        .heartbeatTimeoutMs = DEFAULT_HOST_LOSS_TIMEOUT_MS },
                                      mutationCount);
    expectAllSingleBitMutationsReject(HeartbeatMsg{ .hostUptimeMs = 123456U }, mutationCount);
    expectAllSingleBitMutationsReject(HomeAllMsg{ .timeoutMs = 1000U, .flags = 0U, .reserved = 0U },
                                      mutationCount);
    expectAllSingleBitMutationsReject(
      MoveToMsg{
        .turntableMdeg = 90000, .tiltMdeg = -30000, .settleMs = 250U, .moveFlags = 0U, .reserved = 0U },
      mutationCount);
    expectAllSingleBitMutationsReject(SetLedMsg{ .pwmPermille = 500U, .reserved = 0U }, mutationCount);
    expectAllSingleBitMutationsReject(
      EmergencyStopMsg{ .reason = StopReason::HostLoss, .latchSoftwareFault = 1U }, mutationCount);
    expectAllSingleBitMutationsReject(ClearFaultsMsg{ .faultMask = FaultFlags::AllKnown }, mutationCount);
    expectAllSingleBitMutationsReject(GetStatusMsg{}, mutationCount);
    expectAllSingleBitMutationsReject(MotionReadyMsg{ .actualTurntableMdeg = 90000,
                                                      .actualTiltMdeg = -30000,
                                                      .commandSeq = 123U,
                                                      .motionFlags = 0U,
                                                      .reserved = 0U },
                                      mutationCount);
    expectAllSingleBitMutationsReject(StatusRespMsg{ .systemState = SystemState::Idle,
                                                     .limitFlags = LimitFlags::None,
                                                     .faultFlags = FaultFlags::None,
                                                     .actualTurntableMdeg = 0,
                                                     .actualTiltMdeg = 0,
                                                     .mcuTempDeciC = 250,
                                                     .ledPwmPermille = 500U,
                                                     .lastMotionSeq = 123U },
                                      mutationCount);
    expectAllSingleBitMutationsReject(SetUiStatusMsg{ .screenMode = UiScreenMode::Ready,
                                                      .linkFlags = PcLinkFlags::None,
                                                      .usbIpv4 = {},
                                                      .lanIpv4 = {},
                                                      .scanProgressPct = 100U,
                                                      .reserved = 0U,
                                                      .completedViews = 1U,
                                                      .totalViews = 2U,
                                                      .statusText = {} },
                                      mutationCount);
    expectAllSingleBitMutationsReject(SetPairingPromptMsg{ .action = PairingPromptAction::Show,
                                                           .reserved = 0U,
                                                           .pairingRequestId = 1U,
                                                           .clientIpv4 = {},
                                                           .verificationCode = {},
                                                           .clientLabel = {},
                                                           .timeoutSec = 30U },
                                      mutationCount);
    expectAllSingleBitMutationsReject(UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                                  .controlId = UiControlId::Select,
                                                  .rotaryDelta = 0,
                                                  .pairingRequestId = 0U,
                                                  .reserved = 0U },
                                      mutationCount);
    expectAllSingleBitMutationsReject(
      ShutdownReqMsg{ .reason = ShutdownReason::PowerButtonPress, .reserved = 0U, .gracePeriodMs = 1000U },
      mutationCount);
    expectAllSingleBitMutationsReject(ShutdownAckMsg{ .status = ShutdownAckStatus::AcceptedPoweringOff,
                                                      .reserved = 0U,
                                                      .estimatedPowerOffMs = 1000U },
                                      mutationCount);

    EXPECT_EQ(mutationCount, 10240U);
}

TEST(FirmwareProtocolComprehensive, GoldenWireVectors)
{
    auto nop{ FrameBuffer{} };
    nop[0U] = 0x53U;
    nop[1U] = 0x58U;
    nop[2U] = 0x01U;
    nop[3U] = 0x01U;
    nop[62U] = 0xE6U;
    nop[63U] = 0xAAU;
    auto handshake{ FrameBuffer{} };
    handshake[0U] = 0x53U;
    handshake[1U] = 0x58U;
    handshake[2U] = 0x01U;
    handshake[3U] = 0x05U;
    handshake[5U] = 0x04U;
    handshake[6U] = 0x01U;
    handshake[10U] = 0x01U;
    handshake[62U] = 0x8DU;
    handshake[63U] = 0x7AU;
    auto moveTo{ FrameBuffer{} };
    moveTo[0U] = 0x53U;
    moveTo[1U] = 0x58U;
    moveTo[2U] = 0x01U;
    moveTo[3U] = 0x11U;
    moveTo[5U] = 0x0CU;
    moveTo[6U] = 0x0AU;
    moveTo[10U] = 0x90U;
    moveTo[11U] = 0x5FU;
    moveTo[12U] = 0x01U;
    moveTo[13U] = 0x00U;
    moveTo[14U] = 0xD0U;
    moveTo[15U] = 0x8AU;
    moveTo[16U] = 0xFFU;
    moveTo[17U] = 0xFFU;
    moveTo[18U] = 0xFAU;
    moveTo[62U] = 0x95U;
    moveTo[63U] = 0xD3U;
    auto motionReady{ FrameBuffer{} };
    motionReady[0U] = 0x53U;
    motionReady[1U] = 0x58U;
    motionReady[2U] = 0x01U;
    motionReady[3U] = 0x20U;
    motionReady[5U] = 0x0CU;
    motionReady[6U] = 0x02U;
    motionReady[10U] = 0x90U;
    motionReady[11U] = 0x5FU;
    motionReady[12U] = 0x01U;
    motionReady[13U] = 0x00U;
    motionReady[14U] = 0xD0U;
    motionReady[15U] = 0x8AU;
    motionReady[16U] = 0xFFU;
    motionReady[17U] = 0xFFU;
    motionReady[18U] = 0x0AU;
    motionReady[62U] = 0xB3U;
    motionReady[63U] = 0x0CU;
    auto nack{ FrameBuffer{} };
    nack[0U] = 0x53U;
    nack[1U] = 0x58U;
    nack[2U] = 0x01U;
    nack[3U] = 0x04U;
    nack[4U] = 0x01U;
    nack[5U] = 0x04U;
    nack[6U] = 0x03U;
    nack[8U] = 0x01U;
    nack[10U] = 0x02U;
    nack[11U] = 0x05U;
    nack[12U] = 0x01U;
    nack[62U] = 0x44U;
    nack[63U] = 0x8DU;

    for (const auto& vector : { nop, handshake, moveTo, motionReady, nack }) {
        EXPECT_EQ(
          crc16CcittBitwise(std::span<const std::uint8_t>{ vector }.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)),
          readU16(vector, HEADER_SIZE + MAX_PAYLOAD_SIZE));
        EXPECT_EQ(crc16Ccitt(std::span<const std::uint8_t>{ vector }.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)),
                  readU16(vector, HEADER_SIZE + MAX_PAYLOAD_SIZE));
        const auto decoded{ decodeFrame(vector,
                                        vector[3U] == raw(MsgType::Nop) ||
                                            vector[3U] == raw(MsgType::HandshakeReq) ||
                                            vector[3U] == raw(MsgType::MoveTo)
                                          ? FrameDirection::MasterToSlave
                                          : FrameDirection::SlaveToMaster) };
        EXPECT_EQ(decoded.error, DecodeError::None);
    }

    auto encodedNop{ FrameBuffer{} };
    EXPECT_EQ(encodeFrame(FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                       .msgType = MsgType::Nop,
                                       .flags = FrameFlags::None,
                                       .seq = 0U,
                                       .ackSeq = 0U,
                                       .payloadLength = 0U },
                          NopMsg{},
                          encodedNop)
                .error,
              EncodeError::None);
    EXPECT_EQ(encodedNop, nop);

    auto encodedHandshake{ FrameBuffer{} };
    EXPECT_EQ(encodeFrame(FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                       .msgType = MsgType::HandshakeReq,
                                       .flags = FrameFlags::None,
                                       .seq = 1U,
                                       .ackSeq = 0U,
                                       .payloadLength = 4U },
                          HandshakeReqMsg{ .protocolVersion = 1U,
                                           .hostCapabilities = HostCapabilities::None,
                                           .sessionFlags = 0U,
                                           .reserved = 0U },
                          encodedHandshake)
                .error,
              EncodeError::None);
    EXPECT_EQ(encodedHandshake, handshake);

    auto encodedMove{ FrameBuffer{} };
    EXPECT_EQ(
      encodeFrame(
        FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                     .msgType = MsgType::MoveTo,
                     .flags = FrameFlags::None,
                     .seq = 10U,
                     .ackSeq = 0U,
                     .payloadLength = 12U },
        MoveToMsg{
          .turntableMdeg = 90000, .tiltMdeg = -30000, .settleMs = 250U, .moveFlags = 0U, .reserved = 0U },
        encodedMove)
        .error,
      EncodeError::None);
    EXPECT_EQ(encodedMove, moveTo);

    auto encodedMotion{ FrameBuffer{} };
    EXPECT_EQ(encodeFrame(FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                       .msgType = MsgType::MotionReady,
                                       .flags = FrameFlags::None,
                                       .seq = 2U,
                                       .ackSeq = 0U,
                                       .payloadLength = 12U },
                          MotionReadyMsg{ .actualTurntableMdeg = 90000,
                                          .actualTiltMdeg = -30000,
                                          .commandSeq = 10U,
                                          .motionFlags = 0U,
                                          .reserved = 0U },
                          encodedMotion)
                .error,
              EncodeError::None);
    EXPECT_EQ(encodedMotion, motionReady);
    EXPECT_EQ(motionReady.size(), 64U);

    auto encodedNack{ FrameBuffer{} };
    EXPECT_EQ(encodeFrame(FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                       .msgType = MsgType::Nack,
                                       .flags = FrameFlags::AckValid,
                                       .seq = 3U,
                                       .ackSeq = 1U,
                                       .payloadLength = 4U },
                          NackMsg{ .reason = NackReason::UnsupportedVersion,
                                   .rejectedMsgType = raw(MsgType::HandshakeReq),
                                   .detail = 1U },
                          encodedNack)
                .error,
              EncodeError::None);
    EXPECT_EQ(encodedNack, nack);
}

TEST(FirmwareProtocolComprehensive, ZeroHeapProtocolRoundTripAndStaging)
{
    auto guard{ HeapAllocationGuard{} };
    auto heartbeatFrame{ FrameBuffer{} };
    const auto heartbeatHeader{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                             .msgType = MsgType::Heartbeat,
                                             .flags = FrameFlags::None,
                                             .seq = 7U,
                                             .ackSeq = 0U,
                                             .payloadLength = HeartbeatMsg::WIRE_SIZE } };
    const auto heartbeatEncode{ encodeFrame(
      heartbeatHeader, HeartbeatMsg{ .hostUptimeMs = 123456U }, heartbeatFrame) };
    const auto heartbeatDecode{ decodeFrame(heartbeatFrame, FrameDirection::MasterToSlave) };

    auto staging{ SlaveStaging<4U>{} };
    const auto heartbeatReply{ StatusRespMsg{ .systemState = SystemState::Idle,
                                              .limitFlags = LimitFlags::None,
                                              .faultFlags = FaultFlags::None,
                                              .actualTurntableMdeg = 0,
                                              .actualTiltMdeg = 0,
                                              .mcuTempDeciC = 250,
                                              .ledPwmPermille = 500U,
                                              .lastMotionSeq = 7U } };
    auto clockedOut{ FrameBuffer{} };
    EXPECT_EQ(staging.onTransferComplete(heartbeatFrame, clockedOut).error, DecodeError::None);
    const auto replyStaged{ staging.stageCommandReply(7U, heartbeatReply) };
    auto nopFrame{ FrameBuffer{} };
    const auto nopEncode{ encodeFrame(FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                                   .msgType = MsgType::Nop,
                                                   .flags = FrameFlags::None,
                                                   .seq = 0U,
                                                   .ackSeq = 0U,
                                                   .payloadLength = 0U },
                                      NopMsg{},
                                      nopFrame) };
    const auto transfer{ staging.onTransferComplete(nopFrame, clockedOut) };
    const auto clockedDecode{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    const auto allocationCount{ HeapAllocationGuard::count() };

    EXPECT_EQ(nopEncode.error, EncodeError::None);
    EXPECT_EQ(heartbeatEncode.error, EncodeError::None);
    EXPECT_EQ(heartbeatDecode.error, DecodeError::None);
    EXPECT_TRUE(replyStaged);
    EXPECT_EQ(transfer.error, DecodeError::None);
    EXPECT_EQ(clockedDecode.header.msgType, MsgType::StatusResp);
    EXPECT_EQ(allocationCount, 0U);
}

TEST(FirmwareProtocolComprehensive, AllTwentyMessageTypesRoundTrip)
{
    expectRoundTrip(NopMsg{});
    expectRoundTrip(IdleMsg{});
    expectRoundTrip(AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::ShuttingDown });
    expectRoundTrip(NackMsg{ .reason = NackReason::UnsupportedVersion,
                             .rejectedMsgType = raw(MsgType::HandshakeReq),
                             .detail = 1U });
    expectRoundTrip(HandshakeReqMsg{ .protocolVersion = PROTOCOL_VERSION,
                                     .hostCapabilities = HostCapabilities::CanDisplayPairingPrompt,
                                     .sessionFlags = 0U,
                                     .reserved = 0U });
    expectRoundTrip(HandshakeRespMsg{ .protocolVersion = PROTOCOL_VERSION,
                                      .capabilities = McuCapabilities::AllKnown,
                                      .fwMajor = 255U,
                                      .fwMinor = 255U,
                                      .fwPatch = 65535U,
                                      .systemState = SystemState::ShuttingDown,
                                      .reserved = 0U,
                                      .faultFlags = FaultFlags::AllKnown,
                                      .heartbeatTimeoutMs = DEFAULT_HOST_LOSS_TIMEOUT_MS });
    expectRoundTrip(HeartbeatMsg{ .hostUptimeMs = 0xFFFFFFFFU });
    expectRoundTrip(HomeAllMsg{ .timeoutMs = 65535U, .flags = 0U, .reserved = 0U });
    expectRoundTrip(MoveToMsg{
      .turntableMdeg = -360000, .tiltMdeg = 90000, .settleMs = 10000U, .moveFlags = 0U, .reserved = 0U });
    expectRoundTrip(SetLedMsg{ .pwmPermille = 1000U, .reserved = 0U });
    expectRoundTrip(EmergencyStopMsg{ .reason = StopReason::HostLoss, .latchSoftwareFault = 1U });
    expectRoundTrip(ClearFaultsMsg{ .faultMask = FaultFlags::AllKnown });
    expectRoundTrip(GetStatusMsg{});
    expectRoundTrip(MotionReadyMsg{ .actualTurntableMdeg = std::numeric_limits<std::int32_t>::max(),
                                    .actualTiltMdeg = std::numeric_limits<std::int32_t>::min(),
                                    .commandSeq = 65535U,
                                    .motionFlags = 0x03U,
                                    .reserved = 0U });
    expectRoundTrip(StatusRespMsg{ .systemState = SystemState::Fault,
                                   .limitFlags = LimitFlags::AllKnown,
                                   .faultFlags = FaultFlags::AllKnown,
                                   .actualTurntableMdeg = std::numeric_limits<std::int32_t>::min(),
                                   .actualTiltMdeg = std::numeric_limits<std::int32_t>::max(),
                                   .mcuTempDeciC = std::numeric_limits<std::int16_t>::min(),
                                   .ledPwmPermille = 1000U,
                                   .lastMotionSeq = 65535U });

    auto statusText{ std::array<char, 32U>{} };
    fillPrintable(statusText, 'Z');
    auto usbIpv4{ std::array<std::uint8_t, 4U>{} };
    usbIpv4[0U] = 192U;
    usbIpv4[1U] = 168U;
    usbIpv4[2U] = 55U;
    usbIpv4[3U] = 1U;
    auto lanIpv4{ std::array<std::uint8_t, 4U>{} };
    lanIpv4[0U] = 10U;
    lanIpv4[1U] = 20U;
    lanIpv4[2U] = 30U;
    lanIpv4[3U] = 40U;
    expectRoundTrip(SetUiStatusMsg{ .screenMode = UiScreenMode::ShuttingDown,
                                    .linkFlags = PcLinkFlags::AllKnown,
                                    .usbIpv4 = usbIpv4,
                                    .lanIpv4 = lanIpv4,
                                    .scanProgressPct = 100U,
                                    .reserved = 0U,
                                    .completedViews = 65535U,
                                    .totalViews = 65535U,
                                    .statusText = statusText });

    auto verificationCode{ std::array<char, 8U>{} };
    fillPadded(verificationCode, "ABC123");
    auto clientLabel{ std::array<char, 24U>{} };
    fillPadded(clientLabel, "Solvox-LAN");
    auto clientIpv4{ std::array<std::uint8_t, 4U>{} };
    clientIpv4[0U] = 192U;
    clientIpv4[1U] = 168U;
    clientIpv4[2U] = 1U;
    clientIpv4[3U] = 2U;
    expectRoundTrip(SetPairingPromptMsg{ .action = PairingPromptAction::Show,
                                         .reserved = 0U,
                                         .pairingRequestId = 65535U,
                                         .clientIpv4 = clientIpv4,
                                         .verificationCode = verificationCode,
                                         .clientLabel = clientLabel,
                                         .timeoutSec = 65535U });
    expectRoundTrip(UiEventMsg{ .eventType = UiEventType::RotaryDelta,
                                .controlId = UiControlId::Rotary,
                                .rotaryDelta = -32768,
                                .pairingRequestId = 0U,
                                .reserved = 0U });
    expectRoundTrip(
      ShutdownReqMsg{ .reason = ShutdownReason::CriticalFault, .reserved = 0U, .gracePeriodMs = 65535U });
    expectRoundTrip(
      ShutdownAckMsg{ .status = ShutdownAckStatus::Deferred, .reserved = 0U, .estimatedPowerOffMs = 65535U });

    const auto motionReady{ MotionReadyMsg{
      .actualTurntableMdeg = 1, .actualTiltMdeg = 2, .commandSeq = 3U, .motionFlags = 0U, .reserved = 0U } };
    auto frame{ FrameBuffer{} };
    const auto header{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                    .msgType = MsgType::MotionReady,
                                    .flags = FrameFlags::None,
                                    .seq = 1U,
                                    .ackSeq = 0U,
                                    .payloadLength = 12U } };
    ASSERT_EQ(encodeFrame(header, motionReady, frame).error, EncodeError::None);
    const auto decoded{ decodeFrame(frame, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(decoded.error, DecodeError::None);
    ASSERT_NE(decoded.message.as<MotionReadyMsg>(), nullptr);
    EXPECT_EQ(MotionReadyMsg::WIRE_SIZE, 12U);
    EXPECT_EQ(decoded.header.payloadLength, 12U);

    const auto status{ StatusRespMsg{ .systemState = SystemState::Idle,
                                      .limitFlags = LimitFlags::None,
                                      .faultFlags = FaultFlags::None,
                                      .actualTurntableMdeg = 0,
                                      .actualTiltMdeg = 0,
                                      .mcuTempDeciC = 0,
                                      .ledPwmPermille = 0U,
                                      .lastMotionSeq = 42U } };
    auto statusFrame{ FrameBuffer{} };
    const auto statusHeader{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                          .msgType = MsgType::StatusResp,
                                          .flags = FrameFlags::None,
                                          .seq = 2U,
                                          .ackSeq = 0U,
                                          .payloadLength = 18U } };
    ASSERT_EQ(encodeFrame(statusHeader, status, statusFrame).error, EncodeError::None);
    const auto decodedStatus{ decodeFrame(statusFrame, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(decodedStatus.error, DecodeError::None);
    ASSERT_NE(decodedStatus.message.as<StatusRespMsg>(), nullptr);
    EXPECT_EQ(decodedStatus.message.as<StatusRespMsg>()->lastMotionSeq, 42U);
}

TEST(FirmwareProtocolComprehensive, AllEnumValuesRoundTripOrValidation)
{
    for (std::uint8_t value{ 0U }; value <= 7U; ++value) {
        EXPECT_TRUE(isKnownEnum<SystemState>(value));
    }
    for (std::uint8_t value{ 0U }; value <= 3U; ++value) {
        EXPECT_TRUE(isKnownEnum<StopReason>(value));
    }
    for (std::uint8_t value{ 0U }; value <= 5U; ++value) {
        EXPECT_TRUE(isKnownEnum<UiScreenMode>(value));
    }
    for (std::uint8_t value{ 0U }; value <= 4U; ++value) {
        EXPECT_TRUE(isKnownEnum<UiEventType>(value));
    }
    for (std::uint8_t value{ 0U }; value <= 3U; ++value) {
        EXPECT_TRUE(isKnownEnum<UiControlId>(value));
    }
    for (std::uint8_t value{ 0U }; value <= 3U; ++value) {
        if (value == raw(ShutdownReason::Reserved)) {
            EXPECT_FALSE(isKnownEnum<ShutdownReason>(value));
        }
        else {
            EXPECT_TRUE(isKnownEnum<ShutdownReason>(value));
        }
    }
    for (std::uint8_t value{ 0U }; value <= 3U; ++value) {
        EXPECT_TRUE(isKnownEnum<ShutdownAckStatus>(value));
    }

    auto frame{ frameForTest(MsgType::ShutdownReq, FrameDirection::MasterToSlave, 1U) };
    frame[10U] = raw(ShutdownReason::Reserved);
    recomputeCrc(frame);
    EXPECT_EQ(decodeFrame(frame, FrameDirection::SlaveToMaster).error, DecodeError::InvalidPayloadValue);
}

TEST(FirmwareProtocolComprehensive, DirectionAwareMalformedFrames)
{
    auto badMagic{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    badMagic[0U] ^= 0x01U;
    EXPECT_EQ(decodeFrame(badMagic, FrameDirection::MasterToSlave).error, DecodeError::BadMagic);

    auto badVersion{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    badVersion[2U] = 2U;
    recomputeCrc(badVersion);
    const auto unsupported{ decodeFrame(badVersion, FrameDirection::MasterToSlave) };
    EXPECT_EQ(unsupported.error, DecodeError::UnsupportedVersion);
    EXPECT_EQ(unsupported.rawSeq, 1U);
    EXPECT_EQ(unsupported.rawMsgType, raw(MsgType::Heartbeat));

    auto badCrc{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    badCrc[10U] ^= 0x01U;
    EXPECT_EQ(decodeFrame(badCrc, FrameDirection::MasterToSlave).error, DecodeError::BadCrc);

    auto badLength{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    badLength[5U] = 3U;
    recomputeCrc(badLength);
    EXPECT_EQ(decodeFrame(badLength, FrameDirection::MasterToSlave).error, DecodeError::InvalidPayloadLength);

    auto padding{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    padding[61U] = 1U;
    recomputeCrc(padding);
    EXPECT_EQ(decodeFrame(padding, FrameDirection::MasterToSlave).error, DecodeError::NonZeroPadding);

    auto masterFlag{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    masterFlag[4U] = raw(FrameFlags::AckValid);
    recomputeCrc(masterFlag);
    EXPECT_EQ(decodeFrame(masterFlag, FrameDirection::MasterToSlave).error, DecodeError::InvalidFlags);
    auto reservedFlag{ frameForTest(MsgType::Ack, FrameDirection::SlaveToMaster, 1U) };
    reservedFlag[4U] = 0x04U;
    recomputeCrc(reservedFlag);
    EXPECT_EQ(decodeFrame(reservedFlag, FrameDirection::SlaveToMaster).error, DecodeError::InvalidFlags);

    auto unexpectedAck{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    unexpectedAck[8U] = 7U;
    recomputeCrc(unexpectedAck);
    EXPECT_EQ(decodeFrame(unexpectedAck, FrameDirection::MasterToSlave).error, DecodeError::UnexpectedAckSeq);

    auto zeroAckSeq{ frameForTest(
      MsgType::Ack, FrameDirection::SlaveToMaster, 1U, FrameFlags::AckValid, 7U) };
    writeU16(zeroAckSeq, FRAME_ACK_SEQ_OFFSET, 0U);
    recomputeCrc(zeroAckSeq);
    EXPECT_EQ(decodeFrame(zeroAckSeq, FrameDirection::SlaveToMaster).error, DecodeError::InvalidFlags);

    auto unknown{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    unknown[3U] = 0xFFU;
    recomputeCrc(unknown);
    const auto unknownResult{ decodeFrame(unknown, FrameDirection::MasterToSlave) };
    EXPECT_EQ(unknownResult.error, DecodeError::UnknownMsgType);
    EXPECT_EQ(unknownResult.rawMsgType, 0xFFU);

    auto wrongDirection{ frameForTest(MsgType::MoveTo, FrameDirection::SlaveToMaster, 1U) };
    EXPECT_EQ(decodeFrame(wrongDirection, FrameDirection::SlaveToMaster).error, DecodeError::WrongDirection);

    auto seqZero{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 0U) };
    EXPECT_EQ(decodeFrame(seqZero, FrameDirection::MasterToSlave).error, DecodeError::InvalidPayloadValue);
    auto nopSeq{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 1U) };
    EXPECT_EQ(decodeFrame(nopSeq, FrameDirection::MasterToSlave).error, DecodeError::InvalidPayloadValue);

    auto handshakeVersion{ frameForTest(MsgType::HandshakeReq, FrameDirection::MasterToSlave, 1U) };
    handshakeVersion[10U] = 2U;
    recomputeCrc(handshakeVersion);
    EXPECT_EQ(decodeFrame(handshakeVersion, FrameDirection::MasterToSlave).error,
              DecodeError::UnsupportedVersion);

    auto shutdownReserved{ frameForTest(MsgType::ShutdownReq, FrameDirection::MasterToSlave, 1U) };
    shutdownReserved[10U] = raw(ShutdownReason::Reserved);
    recomputeCrc(shutdownReserved);
    EXPECT_EQ(decodeFrame(shutdownReserved, FrameDirection::SlaveToMaster).error,
              DecodeError::InvalidPayloadValue);

    auto uiControl{ frameForTest(MsgType::SetUiStatus, FrameDirection::MasterToSlave, 1U) };
    uiControl[26U] = 0x1FU;
    recomputeCrc(uiControl);
    EXPECT_EQ(decodeFrame(uiControl, FrameDirection::MasterToSlave).error, DecodeError::InvalidPayloadValue);
    auto uiAfterNul{ frameForTest(MsgType::SetUiStatus, FrameDirection::MasterToSlave, 1U) };
    uiAfterNul[26U] = 0U;
    uiAfterNul[27U] = 'A';
    recomputeCrc(uiAfterNul);
    EXPECT_EQ(decodeFrame(uiAfterNul, FrameDirection::MasterToSlave).error, DecodeError::InvalidPayloadValue);

    auto allZero{ FrameBuffer{} };
    EXPECT_EQ(decodeFrame(allZero, FrameDirection::MasterToSlave).error, DecodeError::BadMagic);
    auto allFF{ FrameBuffer{} };
    allFF.fill(0xFFU);
    EXPECT_EQ(decodeFrame(allFF, FrameDirection::MasterToSlave).error, DecodeError::BadMagic);
    EXPECT_EQ(decodeFrameRaw(nullptr, 64U, FrameDirection::MasterToSlave).error, DecodeError::NullBuffer);
    auto shortBuffer{ std::array<std::uint8_t, 63U>{} };
    EXPECT_EQ(decodeFrame(shortBuffer, FrameDirection::MasterToSlave).error, DecodeError::TruncatedFrame);
    auto longBuffer{ std::array<std::uint8_t, 65U>{} };
    EXPECT_EQ(decodeFrame(longBuffer, FrameDirection::MasterToSlave).error, DecodeError::OversizedFrame);
}

TEST(FirmwareProtocolComprehensive, DecodeErrorToNackReasonParity)
{
    EXPECT_EQ(toNackReason(DecodeError::None), std::nullopt);
    EXPECT_EQ(toNackReason(DecodeError::BadMagic), std::nullopt);
    EXPECT_EQ(toNackReason(DecodeError::BadCrc), NackReason::BadCrc);
    EXPECT_EQ(toNackReason(DecodeError::UnsupportedVersion), NackReason::UnsupportedVersion);
    EXPECT_EQ(toNackReason(DecodeError::InvalidPayloadLength), NackReason::BadLength);
    EXPECT_EQ(toNackReason(DecodeError::TruncatedFrame), std::nullopt);
    EXPECT_EQ(toNackReason(DecodeError::OversizedFrame), std::nullopt);
    EXPECT_EQ(toNackReason(DecodeError::WrongDirection), NackReason::UnknownMessage);
    EXPECT_EQ(toNackReason(DecodeError::UnknownMsgType), NackReason::UnknownMessage);
    EXPECT_EQ(toNackReason(DecodeError::InvalidFlags), NackReason::InvalidValue);
    EXPECT_EQ(toNackReason(DecodeError::UnexpectedAckSeq), NackReason::InvalidValue);
    EXPECT_EQ(toNackReason(DecodeError::NonZeroPadding), NackReason::InvalidValue);
    EXPECT_EQ(toNackReason(DecodeError::InvalidPayloadValue), NackReason::InvalidValue);
    EXPECT_EQ(toNackReason(DecodeError::NullBuffer), std::nullopt);
    EXPECT_EQ(toNackReason(DecodeError::DuplicateSeq), std::nullopt);
}

TEST(FirmwareProtocolComprehensive, IdleRulesAndDecodeOrder)
{
    const auto idleHeaderSeq{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                           .msgType = MsgType::Idle,
                                           .flags = FrameFlags::None,
                                           .seq = 1U,
                                           .ackSeq = 0U,
                                           .payloadLength = 0U } };
    auto frame{ FrameBuffer{} };
    EXPECT_NE(encodeFrame(idleHeaderSeq, IdleMsg{}, frame).error, EncodeError::None);

    const auto idleHeaderFlag{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                            .msgType = MsgType::Idle,
                                            .flags = FrameFlags::PendingEvent,
                                            .seq = 0U,
                                            .ackSeq = 0U,
                                            .payloadLength = 0U } };
    EXPECT_NE(encodeFrame(idleHeaderFlag, IdleMsg{}, frame).error, EncodeError::None);

    const auto idleHeaderAck{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                           .msgType = MsgType::Idle,
                                           .flags = FrameFlags::AckValid,
                                           .seq = 0U,
                                           .ackSeq = 7U,
                                           .payloadLength = 0U } };
    EXPECT_NE(encodeFrame(idleHeaderAck, IdleMsg{}, frame).error, EncodeError::None);

    auto idleDecodedSeq{ frameForTest(MsgType::Idle, FrameDirection::SlaveToMaster, 1U) };
    EXPECT_EQ(decodeFrame(idleDecodedSeq, FrameDirection::SlaveToMaster).error,
              DecodeError::InvalidPayloadValue);
    auto idleDecodedFlag{ frameForTest(
      MsgType::Idle, FrameDirection::SlaveToMaster, 0U, FrameFlags::PendingEvent) };
    EXPECT_EQ(decodeFrame(idleDecodedFlag, FrameDirection::SlaveToMaster).error,
              DecodeError::InvalidPayloadValue);
    auto idleDecodedAck{ frameForTest(
      MsgType::Idle, FrameDirection::SlaveToMaster, 0U, FrameFlags::AckValid, 7U) };
    EXPECT_EQ(decodeFrame(idleDecodedAck, FrameDirection::SlaveToMaster).error,
              DecodeError::InvalidPayloadValue);

    auto unknownLength{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    unknownLength[3U] = 0xFEU;
    unknownLength[5U] = 53U;
    recomputeCrc(unknownLength);
    EXPECT_EQ(decodeFrame(unknownLength, FrameDirection::MasterToSlave).error,
              DecodeError::InvalidPayloadLength);
}

TEST(FirmwareProtocolComprehensive, SlaveStagingTransactionAndPrecedence)
{
    auto staging{ SlaveStaging<4U>{} };
    auto command{ frameForTest(MsgType::MoveTo, FrameDirection::MasterToSlave, 10U) };
    writeI32(command, 10U, 90000);
    writeI32(command, 14U, -30000);
    writeU16(command, 18U, 250U);
    recomputeCrc(command);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);

    const auto ack{ AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Settling } };
    ASSERT_TRUE(staging.stageCommandReply(10U, ack));

    const auto event{ MotionReadyMsg{ .actualTurntableMdeg = 90000,
                                      .actualTiltMdeg = -30000,
                                      .commandSeq = 10U,
                                      .motionFlags = 0U,
                                      .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));

    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto ackDecoded{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(ackDecoded.error, DecodeError::None);
    EXPECT_EQ(ackDecoded.header.msgType, MsgType::Ack);
    EXPECT_EQ(ackDecoded.header.ackSeq, 10U);

    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto eventDecoded{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(eventDecoded.error, DecodeError::None);
    EXPECT_EQ(eventDecoded.header.msgType, MsgType::MotionReady);
    EXPECT_FALSE(staging.dataReady());
}

TEST(FirmwareProtocolComprehensive, SlaveReplyCannotBeOvertakenByAsyncEvent)
{
    auto staging{ SlaveStaging<4U>{} };
    auto command{ frameForTest(MsgType::MoveTo, FrameDirection::MasterToSlave, 10U) };
    writeI32(command, 10U, 90000);
    writeI32(command, 14U, -30000);
    writeU16(command, 18U, 250U);
    recomputeCrc(command);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);

    const auto event{ MotionReadyMsg{ .actualTurntableMdeg = 90000,
                                      .actualTiltMdeg = -30000,
                                      .commandSeq = 10U,
                                      .motionFlags = 0U,
                                      .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    EXPECT_EQ(decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster).header.msgType,
              MsgType::Idle);

    const auto ack{ AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Moving } };
    ASSERT_TRUE(staging.stageCommandReply(10U, ack));
    const auto armedReply{ decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster) };
    ASSERT_EQ(armedReply.error, DecodeError::None);
    EXPECT_EQ(armedReply.header.msgType, MsgType::Ack);
    EXPECT_EQ(armedReply.header.ackSeq, 10U);
    EXPECT_TRUE(hasFlag(armedReply.header.flags, FrameFlags::PendingEvent));

    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::Ack);
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::MotionReady);

    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::DuplicateSeq);
    const auto replay{ decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster) };
    ASSERT_EQ(replay.error, DecodeError::None);
    EXPECT_EQ(replay.header.msgType, MsgType::Ack);
    EXPECT_EQ(replay.header.ackSeq, 10U);
}

TEST(FirmwareProtocolComprehensive, DuplicateBeforeCommandReplyIsRejectedWithoutExecution)
{
    auto staging{ SlaveStaging<4U>{} };
    auto command{ frameForTest(MsgType::MoveTo, FrameDirection::MasterToSlave, 10U) };
    writeI32(command, 10U, 90000);
    writeI32(command, 14U, -30000);
    writeU16(command, 18U, 250U);
    recomputeCrc(command);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);

    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::DuplicateSeq);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::Idle);
    EXPECT_FALSE(staging.dataReady());

    const auto event{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                  .controlId = UiControlId::Select,
                                  .rotaryDelta = 0,
                                  .pairingRequestId = 0U,
                                  .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    EXPECT_EQ(decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster).header.msgType,
              MsgType::Idle);
    EXPECT_FALSE(staging.dataReady());
}

TEST(FirmwareProtocolComprehensive, FailedCommandReplyPreservesPendingCommand)
{
    auto staging{ SlaveStaging<4U>{} };
    auto command{ frameForTest(MsgType::MoveTo, FrameDirection::MasterToSlave, 10U) };
    writeI32(command, 10U, 90000);
    recomputeCrc(command);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);

    const auto validAck{ AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Moving } };
    EXPECT_FALSE(staging.stageCommandReply(0U, validAck));
    const auto invalidAck{ AckMsg{ .ackedMsgType = MsgType::Nop, .systemState = SystemState::Moving } };
    EXPECT_FALSE(staging.stageCommandReply(10U, invalidAck));

    ASSERT_TRUE(staging.stageCommandReply(10U, validAck));
    const auto armedReply{ decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster) };
    ASSERT_EQ(armedReply.error, DecodeError::None);
    EXPECT_EQ(armedReply.header.msgType, MsgType::Ack);
    EXPECT_EQ(armedReply.header.seq, 1U);

    const auto event{ MotionReadyMsg{ .actualTurntableMdeg = 90000,
                                      .actualTiltMdeg = 0,
                                      .commandSeq = 10U,
                                      .motionFlags = 0U,
                                      .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::Ack);
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::MotionReady);
}

TEST(FirmwareProtocolComprehensive, AckValidRequiresNonZeroAckSequenceOnEncode)
{
    auto frame{ FrameBuffer{} };
    const auto header{ FrameHeader{ .protocolVersion = PROTOCOL_VERSION,
                                    .msgType = MsgType::Ack,
                                    .flags = FrameFlags::AckValid,
                                    .seq = 1U,
                                    .ackSeq = 0U,
                                    .payloadLength = AckMsg::WIRE_SIZE } };
    const auto ack{ AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Settling } };
    EXPECT_EQ(encodeFrame(header, ack, frame).error, EncodeError::InvalidHeader);
}

TEST(FirmwareProtocolComprehensive, StaleCommandReplyAckSequenceIsRejectedWithoutMutation)
{
    auto staging{ SlaveStaging<4U>{} };
    auto handshake{ frameForTest(MsgType::HandshakeReq, FrameDirection::MasterToSlave, 1U) };
    handshake[10U] = PROTOCOL_VERSION;
    recomputeCrc(handshake);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(handshake, clockedOut).error, DecodeError::None);

    const auto staleAck{ AckMsg{ .ackedMsgType = MsgType::HandshakeReq,
                                 .systemState = SystemState::HandshakePending } };
    EXPECT_FALSE(staging.stageCommandReply(2U, staleAck));
    const auto event{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                  .controlId = UiControlId::Select,
                                  .rotaryDelta = 0,
                                  .pairingRequestId = 0U,
                                  .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    EXPECT_FALSE(staging.dataReady());
    EXPECT_FALSE(staging.hasPendingReply());

    const auto reply{ HandshakeRespMsg{ .protocolVersion = PROTOCOL_VERSION,
                                        .capabilities = McuCapabilities::None,
                                        .fwMajor = 1U,
                                        .fwMinor = 0U,
                                        .fwPatch = 0U,
                                        .systemState = SystemState::HandshakePending,
                                        .reserved = 0U,
                                        .faultFlags = FaultFlags::None,
                                        .heartbeatTimeoutMs = DEFAULT_HOST_LOSS_TIMEOUT_MS } };
    ASSERT_TRUE(staging.stageCommandReply(1U, reply));
    const auto armed{ decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster) };
    ASSERT_EQ(armed.error, DecodeError::None);
    EXPECT_EQ(armed.header.msgType, MsgType::HandshakeResp);
    EXPECT_EQ(armed.header.seq, 2U);
}

TEST(FirmwareProtocolComprehensive, SlaveStagingPendingEventDrainsToIdle)
{
    auto staging{ SlaveStaging<4U>{} };
    const auto eventOne{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                     .controlId = UiControlId::Select,
                                     .rotaryDelta = 0,
                                     .pairingRequestId = 0U,
                                     .reserved = 0U } };
    const auto eventTwo{ UiEventMsg{ .eventType = UiEventType::ButtonRelease,
                                     .controlId = UiControlId::Back,
                                     .rotaryDelta = 0,
                                     .pairingRequestId = 0U,
                                     .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(eventOne));
    ASSERT_TRUE(staging.enqueueAsync(eventTwo));
    EXPECT_EQ(staging.queuedAsyncCount(), 1U);

    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(hasFlag(static_cast<FrameFlags>(clockedOut[4U]), FrameFlags::PendingEvent), false);

    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::UiEvent);
    EXPECT_EQ(staging.queuedAsyncCount(), 0U);

    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::Idle);
    EXPECT_FALSE(staging.dataReady());
}

TEST(FirmwareProtocolComprehensive, SlaveStagingAsyncQueueOverflowAndStatusFault)
{
    auto staging{ SlaveStaging<2U>{} };
    const auto event{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                  .controlId = UiControlId::Select,
                                  .rotaryDelta = 0,
                                  .pairingRequestId = 0U,
                                  .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    ASSERT_TRUE(staging.enqueueAsync(event));
    ASSERT_TRUE(staging.enqueueAsync(event));
    EXPECT_FALSE(staging.enqueueAsync(event));
    EXPECT_EQ(staging.queuedAsyncCount(), 2U);

    auto status{ StatusRespMsg{ .systemState = SystemState::Fault,
                                .limitFlags = LimitFlags::HardwareEStopAsserted,
                                .faultFlags = FaultFlags::HardwareEStop,
                                .actualTurntableMdeg = 0,
                                .actualTiltMdeg = 0,
                                .mcuTempDeciC = 0,
                                .ledPwmPermille = 0U,
                                .lastMotionSeq = 0U } };
    auto faultStaging{ SlaveStaging<2U>{} };
    EXPECT_TRUE(faultStaging.enqueueAsync(status));
}

TEST(FirmwareProtocolComprehensive, SlaveArmedFrameAndDedicatedReplySlot)
{
    auto staging{ SlaveStaging<2U>{} };
    const auto event{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                  .controlId = UiControlId::Select,
                                  .rotaryDelta = 0,
                                  .pairingRequestId = 0U,
                                  .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    const auto armedBefore{ staging.currentTxFrame() };
    const auto ack{ AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Moving } };
    auto command{ frameForTest(MsgType::MoveTo, FrameDirection::MasterToSlave, 10U) };
    writeI32(command, 10U, 90000);
    recomputeCrc(command);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);
    EXPECT_EQ(clockedOut, armedBefore);
    ASSERT_TRUE(staging.stageCommandReply(10U, ack));
    EXPECT_FALSE(staging.hasPendingReply());

    ASSERT_TRUE(staging.enqueueAsync(event));
    ASSERT_TRUE(staging.enqueueAsync(event));
    EXPECT_FALSE(staging.enqueueAsync(event));
    EXPECT_FALSE(staging.hasPendingReply());

    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto reply{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(reply.error, DecodeError::None);
    EXPECT_EQ(reply.header.msgType, MsgType::Ack);
    EXPECT_EQ(reply.header.ackSeq, 10U);

    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::UiEvent);
}

TEST(FirmwareProtocolComprehensive, SlaveAutomaticNackBadCrcAndUnknownType)
{
    auto badCrcStaging{ SlaveStaging<4U>{} };
    auto badCrc{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    badCrc[10U] ^= 0x01U;
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(badCrcStaging.onTransferComplete(badCrc, clockedOut).error, DecodeError::BadCrc);

    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(badCrcStaging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto badCrcReply{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(badCrcReply.error, DecodeError::None);
    ASSERT_NE(badCrcReply.message.as<NackMsg>(), nullptr);
    EXPECT_EQ(badCrcReply.message.as<NackMsg>()->reason, NackReason::BadCrc);
    EXPECT_EQ(badCrcReply.header.flags, FrameFlags::None);
    EXPECT_EQ(badCrcReply.header.ackSeq, 0U);
    EXPECT_EQ(badCrcReply.message.as<NackMsg>()->rejectedMsgType, 0U);

    auto unknownStaging{ SlaveStaging<4U>{} };
    auto unknown{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 1U) };
    unknown[3U] = 0xFEU;
    recomputeCrc(unknown);
    ASSERT_EQ(unknownStaging.onTransferComplete(unknown, clockedOut).error, DecodeError::UnknownMsgType);
    ASSERT_EQ(unknownStaging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto unknownReply{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(unknownReply.error, DecodeError::None);
    ASSERT_NE(unknownReply.message.as<NackMsg>(), nullptr);
    EXPECT_EQ(unknownReply.message.as<NackMsg>()->reason, NackReason::UnknownMessage);
    EXPECT_EQ(unknownReply.message.as<NackMsg>()->rejectedMsgType, 0xFEU);

    auto mismatchStaging{ SlaveStaging<4U>{} };
    auto mismatched{ frameForTest(MsgType::HandshakeReq, FrameDirection::MasterToSlave, 1U) };
    mismatched[2U] = 2U;
    mismatched[3U] = 0xFEU;
    mismatched[5U] = 4U;
    recomputeCrc(mismatched);
    ASSERT_EQ(mismatchStaging.onTransferComplete(mismatched, clockedOut).error,
              DecodeError::UnsupportedVersion);
    ASSERT_EQ(mismatchStaging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto mismatchReply{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(mismatchReply.error, DecodeError::None);
    ASSERT_NE(mismatchReply.message.as<NackMsg>(), nullptr);
    EXPECT_EQ(mismatchReply.message.as<NackMsg>()->reason, NackReason::UnsupportedVersion);
    EXPECT_EQ(mismatchReply.message.as<NackMsg>()->rejectedMsgType, 0xFEU);
}

TEST(FirmwareProtocolComprehensive, CommandReplyWinsAfterGarbledAwaitingTransfer)
{
    auto staging{ SlaveStaging<4U>{} };
    auto command{ frameForTest(MsgType::MoveTo, FrameDirection::MasterToSlave, 21U) };
    writeI32(command, 10U, 45000);
    recomputeCrc(command);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);

    auto garbled{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 22U) };
    garbled[10U] ^= 0x01U;
    ASSERT_EQ(staging.onTransferComplete(garbled, clockedOut).error, DecodeError::BadCrc);
    EXPECT_FALSE(staging.hasPendingReply());

    const auto ack{ AckMsg{ .ackedMsgType = MsgType::MoveTo, .systemState = SystemState::Moving } };
    ASSERT_TRUE(staging.stageCommandReply(21U, ack));
    const auto armed{ decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster) };
    ASSERT_EQ(armed.error, DecodeError::None);
    EXPECT_EQ(armed.header.msgType, MsgType::Ack);
    EXPECT_EQ(armed.header.ackSeq, 21U);
}

TEST(FirmwareProtocolComprehensive, HandshakeClearsOccupiedReplySlot)
{
    auto staging{ SlaveStaging<4U>{} };
    const auto event{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                  .controlId = UiControlId::Select,
                                  .rotaryDelta = 0,
                                  .pairingRequestId = 0U,
                                  .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    auto heartbeat{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 7U) };
    writeU32(heartbeat, 10U, 123456U);
    recomputeCrc(heartbeat);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(heartbeat, clockedOut).error, DecodeError::None);
    const auto oldAck{ AckMsg{ .ackedMsgType = MsgType::Heartbeat, .systemState = SystemState::Idle } };
    ASSERT_TRUE(staging.stageCommandReply(7U, oldAck));
    EXPECT_FALSE(staging.hasPendingReply());
    EXPECT_EQ(decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster).header.msgType,
              MsgType::Ack);

    auto handshake{ frameForTest(MsgType::HandshakeReq, FrameDirection::MasterToSlave, 1U) };
    handshake[10U] = PROTOCOL_VERSION;
    recomputeCrc(handshake);
    ASSERT_EQ(staging.onTransferComplete(handshake, clockedOut).error, DecodeError::None);

    const auto handshakeResp{ HandshakeRespMsg{ .protocolVersion = PROTOCOL_VERSION,
                                                .capabilities = McuCapabilities::None,
                                                .fwMajor = 1U,
                                                .fwMinor = 0U,
                                                .fwPatch = 0U,
                                                .systemState = SystemState::HandshakePending,
                                                .reserved = 0U,
                                                .faultFlags = FaultFlags::None,
                                                .heartbeatTimeoutMs = DEFAULT_HOST_LOSS_TIMEOUT_MS } };
    ASSERT_TRUE(staging.stageCommandReply(1U, handshakeResp));
    const auto armed{ decodeFrame(staging.currentTxFrame(), FrameDirection::SlaveToMaster) };
    ASSERT_EQ(armed.error, DecodeError::None);
    EXPECT_EQ(armed.header.msgType, MsgType::HandshakeResp);
    EXPECT_EQ(armed.header.ackSeq, 1U);
}

TEST(FirmwareProtocolComprehensive, SlaveCollisionReplyPrecedence)
{
    auto staging{ SlaveStaging<4U>{} };
    const auto event{ UiEventMsg{ .eventType = UiEventType::ButtonPress,
                                  .controlId = UiControlId::Select,
                                  .rotaryDelta = 0,
                                  .pairingRequestId = 0U,
                                  .reserved = 0U } };
    ASSERT_TRUE(staging.enqueueAsync(event));
    ASSERT_TRUE(staging.enqueueAsync(event));
    const auto armedEvent{ staging.currentTxFrame() };

    auto command{ frameForTest(MsgType::SetLed, FrameDirection::MasterToSlave, 25U) };
    const auto ack{ AckMsg{ .ackedMsgType = MsgType::SetLed, .systemState = SystemState::Idle } };
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(command, clockedOut).error, DecodeError::None);
    EXPECT_EQ(clockedOut, armedEvent);
    ASSERT_TRUE(staging.stageCommandReply(25U, ack));

    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto reply{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(reply.error, DecodeError::None);
    EXPECT_EQ(reply.header.msgType, MsgType::Ack);
    EXPECT_EQ(reply.header.ackSeq, 25U);

    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto remainingEvent{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(remainingEvent.error, DecodeError::None);
    EXPECT_EQ(remainingEvent.header.msgType, MsgType::UiEvent);
}

TEST(FirmwareProtocolComprehensive, SlaveHeartbeatUsesStatusRespAndSequenceWrap)
{
    auto staging{ SlaveStaging<4U>{} };
    auto heartbeat{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 42U) };
    writeU32(heartbeat, 10U, 123456U);
    recomputeCrc(heartbeat);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(heartbeat, clockedOut).error, DecodeError::None);
    const auto status{ StatusRespMsg{ .systemState = SystemState::Idle,
                                      .limitFlags = LimitFlags::None,
                                      .faultFlags = FaultFlags::None,
                                      .actualTurntableMdeg = 0,
                                      .actualTiltMdeg = 0,
                                      .mcuTempDeciC = 250,
                                      .ledPwmPermille = 0U,
                                      .lastMotionSeq = 42U } };
    ASSERT_TRUE(staging.stageCommandReply(42U, status));
    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    ASSERT_EQ(staging.onTransferComplete(nop, clockedOut).error, DecodeError::None);
    const auto reply{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(reply.error, DecodeError::None);
    EXPECT_EQ(reply.header.msgType, MsgType::StatusResp);
    EXPECT_EQ(reply.header.ackSeq, 42U);
    ASSERT_NE(reply.message.as<StatusRespMsg>(), nullptr);
    EXPECT_EQ(reply.message.as<StatusRespMsg>()->lastMotionSeq, 42U);

    EXPECT_EQ(nextSeq(0xFFFEU), 0xFFFFU);
    EXPECT_EQ(nextSeq(0xFFFFU), 1U);
}

TEST(FirmwareProtocolComprehensive, SlaveFullSequenceWrapCheck)
{
    auto staging{ SlaveStaging<4U>{} };
    auto nop{ frameForTest(MsgType::Nop, FrameDirection::MasterToSlave, 0U) };
    auto clockedOut{ FrameBuffer{} };
    const auto ack{ AckMsg{ .ackedMsgType = MsgType::Heartbeat, .systemState = SystemState::Idle } };
    std::uint16_t lastSeq{ 0U };
    auto wrapMismatch{ false };
    std::uint16_t seqAtFffe{ 0U };
    std::uint16_t seqAtFfff{ 0U };
    std::uint16_t seqAtOne{ 0U };
    for (std::uint32_t index{ 1U }; index <= 65536U; ++index) {
        const auto masterSeq{ static_cast<std::uint16_t>(index == 65536U ? 1U : index) };
        auto heartbeat{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, masterSeq) };
        writeU32(heartbeat, 10U, index);
        recomputeCrc(heartbeat);
        if (staging.onTransferComplete(heartbeat, clockedOut).error != DecodeError::None) {
            wrapMismatch = true;
        }
        if (!staging.stageCommandReply(masterSeq, ack)) {
            wrapMismatch = true;
        }
        if (staging.onTransferComplete(nop, clockedOut).error != DecodeError::None) {
            wrapMismatch = true;
        }
        lastSeq = readU16(clockedOut, 6U);
        if (index == 65534U) {
            seqAtFffe = lastSeq;
        }
        if (index == 65535U) {
            seqAtFfff = lastSeq;
        }
        if (index == 65536U) {
            seqAtOne = lastSeq;
        }
    }
    EXPECT_FALSE(wrapMismatch);
    EXPECT_EQ(seqAtFffe, 0xFFFEU);
    EXPECT_EQ(seqAtFfff, 0xFFFFU);
    EXPECT_EQ(seqAtOne, 1U);
    EXPECT_EQ(lastSeq, 1U);
}

TEST(FirmwareProtocolComprehensive, SlaveStagingDuplicateHandshakeAndWrap)
{
    auto staging{ SlaveStaging<4U>{} };
    auto heartbeat{ frameForTest(MsgType::Heartbeat, FrameDirection::MasterToSlave, 7U) };
    writeU32(heartbeat, 10U, 123456U);
    recomputeCrc(heartbeat);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(staging.onTransferComplete(heartbeat, clockedOut).error, DecodeError::None);

    const auto ack{ AckMsg{ .ackedMsgType = MsgType::Heartbeat, .systemState = SystemState::Idle } };
    ASSERT_TRUE(staging.stageCommandReply(7U, ack));
    ASSERT_EQ(staging.onTransferComplete(heartbeat, clockedOut).error, DecodeError::DuplicateSeq);
    const auto replay{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(replay.error, DecodeError::None);
    EXPECT_EQ(replay.header.msgType, MsgType::Ack);
    EXPECT_EQ(replay.header.ackSeq, 7U);

    auto handshake{ frameForTest(MsgType::HandshakeReq, FrameDirection::MasterToSlave, 1U) };
    handshake[10U] = PROTOCOL_VERSION;
    recomputeCrc(handshake);
    ASSERT_EQ(staging.onTransferComplete(handshake, clockedOut).error, DecodeError::None);
    ASSERT_EQ(staging.onTransferComplete(handshake, clockedOut).error, DecodeError::None);
    EXPECT_EQ(nextSeq(0xFFFFU), 1U);
    EXPECT_EQ(nextSeq(42U), 43U);
}

TEST(FirmwareProtocolComprehensive, DeterministicMutationFuzz)
{
    auto prngState{ std::uint32_t{ 0xC001D00DU } };
    const auto nextRandom{ [&prngState]() noexcept -> std::uint32_t {
        prngState ^= prngState << 13U;
        prngState ^= prngState >> 17U;
        prngState ^= prngState << 5U;
        return prngState;
    } };

    auto crcMismatchAccepted{ false };
    auto errorWithNonIdleTag{ false };
    std::uint32_t badCrcCount{ 0U };
    std::uint32_t postCrcErrorCount{ 0U };
    for (std::uint32_t iteration{ 0U }; iteration < 1000000U; ++iteration) {
        auto frame{ frameForTest(
          MsgType::Heartbeat, FrameDirection::MasterToSlave, static_cast<std::uint16_t>(iteration + 1U)) };
        const auto mode{ nextRandom() % 10U };
        if (mode == 0U || mode == 1U) {
            const auto mutations{ mode == 0U ? 1U : 2U + (nextRandom() % 8U) };
            for (std::uint32_t mutation{ 0U }; mutation < mutations; ++mutation) {
                frame[nextRandom() % FRAME_MTU] ^= static_cast<std::uint8_t>(nextRandom());
            }
        }
        else if (mode == 2U || mode == 3U) {
            const auto burstStart{ HEADER_SIZE + (nextRandom() % MAX_PAYLOAD_SIZE) };
            const auto burstLength{ 2U + (nextRandom() % 15U) };
            for (std::uint32_t index{ 0U }; index < burstLength; ++index) {
                frame[(burstStart + index) % (HEADER_SIZE + MAX_PAYLOAD_SIZE)] ^=
                  static_cast<std::uint8_t>(nextRandom());
            }
        }
        else if (mode == 4U || mode == 5U || mode == 6U) {
            frame[nextRandom() % FRAME_MTU] ^= static_cast<std::uint8_t>(1U << (nextRandom() & 7U));
        }
        else if (mode == 7U || mode == 8U) {
            frame[3U] = static_cast<std::uint8_t>(nextRandom());
            frame[4U] = static_cast<std::uint8_t>(nextRandom());
            frame[5U] = static_cast<std::uint8_t>(nextRandom() % 64U);
            recomputeCrc(frame);
        }
        else {
            frame[2U] = static_cast<std::uint8_t>(1U + (nextRandom() % 3U));
            recomputeCrc(frame);
        }

        const auto wireChecksum{ readU16(frame, HEADER_SIZE + MAX_PAYLOAD_SIZE) };
        const auto computedChecksum{ crc16Ccitt(
          std::span<const std::uint8_t>{ frame }.first(HEADER_SIZE + MAX_PAYLOAD_SIZE)) };
        const auto crcMatches{ wireChecksum == computedChecksum };
        const auto result{ decodeFrame(frame, FrameDirection::MasterToSlave) };
        if (frame[0U] == MAGIC_S && frame[1U] == MAGIC_X && frame[2U] == PROTOCOL_VERSION && !crcMatches) {
            ++badCrcCount;
            if (result.error != DecodeError::BadCrc) {
                crcMismatchAccepted = true;
            }
        }
        if (crcMatches && result.error != DecodeError::None) {
            ++postCrcErrorCount;
        }
        if (!crcMatches && result.error == DecodeError::None) {
            crcMismatchAccepted = true;
        }
        if (result.error != DecodeError::None && result.message.type != MsgType::Idle) {
            errorWithNonIdleTag = true;
        }
    }
    EXPECT_FALSE(crcMismatchAccepted);
    EXPECT_FALSE(errorWithNonIdleTag);
    EXPECT_GT(badCrcCount, 500000U);
    EXPECT_GT(postCrcErrorCount, 50000U);
    RecordProperty("badCrcCount", badCrcCount);
    RecordProperty("postCrcErrorCount", postCrcErrorCount);
}

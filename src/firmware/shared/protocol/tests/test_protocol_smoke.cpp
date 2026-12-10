#include <svx/firmware/protocol/protocol.hpp>

#include <gtest/gtest.h>

TEST(FirmwareProtocol, ContractConstantsMatchMotionLink)
{
    EXPECT_EQ(svx::firmware::protocol::PROTOCOL_VERSION, 1U);
    EXPECT_EQ(svx::firmware::protocol::FRAME_MTU, 64U);
}

TEST(FirmwareProtocol, RoundTripsGoldenNop)
{
    using namespace svx::firmware::protocol;
    const auto header{ FrameHeader{
      .protocolVersion = PROTOCOL_VERSION,
      .msgType = MsgType::Nop,
      .flags = FrameFlags::None,
      .seq = 0U,
      .ackSeq = 0U,
      .payloadLength = 0U,
    } };
    auto frame{ FrameBuffer{} };
    const auto encoded{ encodeFrame(header, NopMsg{}, frame) };
    ASSERT_EQ(encoded.error, EncodeError::None);
    EXPECT_EQ(frame[62U], 0xE6U);
    EXPECT_EQ(frame[63U], 0xAAU);

    const auto decoded{ decodeFrame(frame, FrameDirection::MasterToSlave) };
    EXPECT_EQ(decoded.error, DecodeError::None);
    ASSERT_NE(decoded.message.as<NopMsg>(), nullptr);
}

TEST(FirmwareProtocol, EncodesGoldenMoveTo)
{
    using namespace svx::firmware::protocol;
    const auto header{ FrameHeader{
      .protocolVersion = PROTOCOL_VERSION,
      .msgType = MsgType::MoveTo,
      .flags = FrameFlags::None,
      .seq = 10U,
      .ackSeq = 0U,
      .payloadLength = 12U,
    } };
    const auto command{ MoveToMsg{
      .turntableMdeg = 90000,
      .tiltMdeg = -30000,
      .settleMs = 250U,
      .moveFlags = 0U,
      .reserved = 0U,
    } };
    auto frame{ FrameBuffer{} };
    ASSERT_EQ(encodeFrame(header, command, frame).error, EncodeError::None);
    EXPECT_EQ(frame[62U], 0x95U);
    EXPECT_EQ(frame[63U], 0xD3U);

    const auto decoded{ decodeFrame(frame, FrameDirection::MasterToSlave) };
    ASSERT_EQ(decoded.error, DecodeError::None);
    ASSERT_NE(decoded.message.as<MoveToMsg>(), nullptr);
    EXPECT_EQ(*decoded.message.as<MoveToMsg>(), command);
}

TEST(FirmwareProtocol, SlaveChannelPreservesReplyAndAsyncEventPrecedence)
{
    using namespace svx::firmware::protocol;
    auto channel{ SlaveChannel<4U>{} };
    const auto event{ MotionReadyMsg{
      .actualTurntableMdeg = 90000,
      .actualTiltMdeg = -30000,
      .commandSeq = 10U,
      .motionFlags = 0U,
      .reserved = 0U,
    } };
    ASSERT_TRUE(channel.enqueueAsync(event));

    const auto commandHeader{ FrameHeader{
      .protocolVersion = PROTOCOL_VERSION,
      .msgType = MsgType::MoveTo,
      .flags = FrameFlags::None,
      .seq = 10U,
      .ackSeq = 0U,
      .payloadLength = 12U,
    } };
    auto commandFrame{ FrameBuffer{} };
    ASSERT_EQ(encodeFrame(commandHeader,
                          MoveToMsg{
                            .turntableMdeg = 90000,
                            .tiltMdeg = -30000,
                            .settleMs = 250U,
                            .moveFlags = 0U,
                            .reserved = 0U,
                          },
                          commandFrame)
                .error,
              EncodeError::None);
    auto clockedOut{ FrameBuffer{} };
    ASSERT_EQ(channel.onTransferComplete(commandFrame, clockedOut).error, DecodeError::None);
    EXPECT_EQ(readU16(clockedOut, 6U), 1U);
    EXPECT_EQ(decodeFrame(clockedOut, FrameDirection::SlaveToMaster).header.msgType, MsgType::MotionReady);

    const auto ack{ AckMsg{
      .ackedMsgType = MsgType::MoveTo,
      .systemState = SystemState::Settling,
    } };
    ASSERT_TRUE(channel.stageCommandReply(10U, ack));
    auto nopFrame{ FrameBuffer{} };
    ASSERT_EQ(encodeFrame(
                FrameHeader{
                  .protocolVersion = PROTOCOL_VERSION,
                  .msgType = MsgType::Nop,
                  .flags = FrameFlags::None,
                  .seq = 0U,
                  .ackSeq = 0U,
                  .payloadLength = 0U,
                },
                NopMsg{},
                nopFrame)
                .error,
              EncodeError::None);
    ASSERT_EQ(channel.onTransferComplete(nopFrame, clockedOut).error, DecodeError::None);
    const auto decodedAck{ decodeFrame(clockedOut, FrameDirection::SlaveToMaster) };
    ASSERT_EQ(decodedAck.error, DecodeError::None);
    EXPECT_EQ(decodedAck.header.msgType, MsgType::Ack);
    EXPECT_EQ(decodedAck.header.ackSeq, 10U);
}

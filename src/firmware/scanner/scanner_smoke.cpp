#include "scanner_smoke.hpp"

#include "cuda_core_api.h"
#include "svx/api/client/client_api.hpp"
#include "svx/firmware/protocol/protocol.hpp"

namespace svx::scanner
{
    namespace
    {
        [[nodiscard]] bool protocolSmokeCheck(int platformValue, const svx_abi_version_t& abiVersion) noexcept
        {
            namespace protocol = svx::firmware::protocol;

            protocol::FrameBuffer frame{};
            const protocol::FrameHeader requestHeader{
                .protocolVersion = protocol::PROTOCOL_VERSION,
                .msgType = protocol::HandshakeReqMsg::MSG_TYPE,
                .flags = protocol::FrameFlags::None,
                .seq = static_cast<std::uint16_t>(platformValue),
                .ackSeq = 0U,
                .payloadLength = protocol::HandshakeReqMsg::WIRE_SIZE,
            };
            const protocol::HandshakeReqMsg request{};
            if (protocol::encodeFrame(requestHeader, request, frame).error != protocol::EncodeError::None) {
                return false;
            }
            const auto masterDecode{ protocol::decodeFrame(frame, protocol::FrameDirection::MasterToSlave) };
            if (masterDecode.error != protocol::DecodeError::None ||
                masterDecode.message.as<protocol::HandshakeReqMsg>() == nullptr) {
                return false;
            }

            const auto motionReady{ protocol::MotionReadyMsg{
              .actualTurntableMdeg =
                static_cast<std::int32_t>(platformValue + static_cast<int>(abiVersion.major)),
              .actualTiltMdeg = static_cast<std::int32_t>(abiVersion.minor),
              .commandSeq = requestHeader.seq,
              .motionFlags = 0U,
              .reserved = 0U,
            } };
            const protocol::FrameHeader replyHeader{
                .protocolVersion = protocol::PROTOCOL_VERSION,
                .msgType = protocol::MotionReadyMsg::MSG_TYPE,
                .flags = protocol::FrameFlags::None,
                .seq = static_cast<std::uint16_t>(platformValue + 1),
                .ackSeq = 0U,
                .payloadLength = protocol::MotionReadyMsg::WIRE_SIZE,
            };
            if (protocol::encodeFrame(replyHeader, motionReady, frame).error != protocol::EncodeError::None) {
                return false;
            }
            const auto slaveDecode{ protocol::decodeFrame(frame, protocol::FrameDirection::SlaveToMaster) };
            const auto* decodedMotionReady{ slaveDecode.message.as<protocol::MotionReadyMsg>() };
            return slaveDecode.error == protocol::DecodeError::None && decodedMotionReady != nullptr &&
                   *decodedMotionReady == motionReady;
        }
    } // namespace

    int platformMarker() noexcept;

    int scannerSmokeValue() noexcept
    {
        static_assert(svx::api::client::API_VERSION_MAJOR == 1U);
        static_assert(svx::api::client::API_VERSION_MINOR == 0U);
        const svx_abi_version_t abiVersion{ svx_get_abi_version() };
        const auto marker{ platformMarker() };
        return protocolSmokeCheck(marker, abiVersion)
                 ? marker + static_cast<int>(abiVersion.major + abiVersion.minor)
                 : -1;
    }
} // namespace svx::scanner

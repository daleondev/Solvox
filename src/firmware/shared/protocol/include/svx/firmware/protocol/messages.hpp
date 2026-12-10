#ifndef SVX_FIRMWARE_PROTOCOL_MESSAGES_HPP
#define SVX_FIRMWARE_PROTOCOL_MESSAGES_HPP

#include "svx/firmware/protocol/types.hpp"
#include "svx/firmware/protocol/wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace svx::firmware::protocol
{
    template<typename Enum, typename Value>
    [[nodiscard]] constexpr auto isKnownEnum(Value value) noexcept -> bool
    {
        (void)value;
        return false;
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<NackReason>(std::uint8_t value) noexcept -> bool
    {
        return value >= raw(NackReason::BadCrc) && value <= raw(NackReason::InternalFault);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<SystemState>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(SystemState::ShuttingDown);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<StopReason>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(StopReason::HostLoss);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<UiScreenMode>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(UiScreenMode::ShuttingDown);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<UiEventType>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(UiEventType::PairingRejected);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<UiControlId>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(UiControlId::PairingPrompt);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<PairingPromptAction>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(PairingPromptAction::Show);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<ShutdownReason>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(ShutdownReason::CriticalFault) && value != raw(ShutdownReason::Reserved);
    }

    template<>
    [[nodiscard]] constexpr auto isKnownEnum<ShutdownAckStatus>(std::uint8_t value) noexcept -> bool
    {
        return value <= raw(ShutdownAckStatus::Deferred);
    }

    [[nodiscard]] constexpr auto bitsOnly(std::uint32_t value, std::uint32_t knownBits) noexcept -> bool
    {
        return (value & ~knownBits) == 0U;
    }

    struct NopMsg final
    {
        static constexpr auto WIRE_SIZE{ 0U };
        static constexpr auto MSG_TYPE{ MsgType::Nop };
        [[nodiscard]] constexpr auto operator==(const NopMsg&) const noexcept -> bool = default;
        [[nodiscard]] static constexpr auto encodePayload(std::span<std::uint8_t> data) noexcept -> bool
        {
            (void)data;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          NopMsg& message) noexcept -> bool
        {
            (void)data;
            (void)message;
            return true;
        }
    };

    struct IdleMsg final
    {
        static constexpr auto WIRE_SIZE{ 0U };
        static constexpr auto MSG_TYPE{ MsgType::Idle };
        [[nodiscard]] constexpr auto operator==(const IdleMsg&) const noexcept -> bool = default;
        [[nodiscard]] static constexpr auto encodePayload(std::span<std::uint8_t> data) noexcept -> bool
        {
            (void)data;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          IdleMsg& message) noexcept -> bool
        {
            (void)data;
            (void)message;
            return true;
        }
    };

    struct AckMsg final
    {
        static constexpr auto WIRE_SIZE{ 2U };
        static constexpr auto MSG_TYPE{ MsgType::Ack };
        MsgType ackedMsgType{ MsgType::Nop };
        SystemState systemState{ SystemState::Boot };
        [[nodiscard]] constexpr auto operator==(const AckMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownMsgType(raw(ackedMsgType)) || ackedMsgType == MsgType::Nop ||
                directionFor(ackedMsgType) != FrameDirection::MasterToSlave ||
                !isKnownEnum<SystemState>(raw(systemState))) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(ackedMsgType);
            data[PAYLOAD_OFFSET_1] = raw(systemState);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          AckMsg& message) noexcept -> bool
        {
            if (!isKnownMsgType(data[PAYLOAD_OFFSET_0]) ||
                static_cast<MsgType>(data[PAYLOAD_OFFSET_0]) == MsgType::Nop ||
                !isKnownEnum<SystemState>(data[PAYLOAD_OFFSET_1])) {
                return false;
            }
            message.ackedMsgType = static_cast<MsgType>(data[PAYLOAD_OFFSET_0]);
            if (directionFor(message.ackedMsgType) != FrameDirection::MasterToSlave) {
                return false;
            }
            message.systemState = static_cast<SystemState>(data[PAYLOAD_OFFSET_1]);
            return true;
        }
    };

    struct NackMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::Nack };
        NackReason reason{ NackReason::InternalFault };
        std::uint8_t rejectedMsgType{ 0U };
        std::uint16_t detail{ 0U };
        [[nodiscard]] constexpr auto operator==(const NackMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<NackReason>(raw(reason)) || reason == NackReason::BadMagic) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(reason);
            data[PAYLOAD_OFFSET_1] = rejectedMsgType;
            writeU16(data, PAYLOAD_OFFSET_2, detail);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          NackMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<NackReason>(data[PAYLOAD_OFFSET_0]) ||
                static_cast<NackReason>(data[PAYLOAD_OFFSET_0]) == NackReason::BadMagic) {
                return false;
            }
            message.reason = static_cast<NackReason>(data[PAYLOAD_OFFSET_0]);
            message.rejectedMsgType = data[PAYLOAD_OFFSET_1];
            message.detail = readU16(data, PAYLOAD_OFFSET_2);
            return true;
        }
    };

    struct HandshakeReqMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::HandshakeReq };
        std::uint8_t protocolVersion{ PROTOCOL_VERSION };
        HostCapabilities hostCapabilities{ HostCapabilities::None };
        std::uint8_t sessionFlags{ 0U };
        std::uint8_t reserved{ 0U };
        [[nodiscard]] constexpr auto operator==(const HandshakeReqMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (protocolVersion != PROTOCOL_VERSION ||
                !bitsOnly(raw(hostCapabilities), raw(HostCapabilities::AllKnown)) || sessionFlags != 0U ||
                reserved != 0U) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = protocolVersion;
            data[PAYLOAD_OFFSET_1] = raw(hostCapabilities);
            data[PAYLOAD_OFFSET_2] = sessionFlags;
            data[PAYLOAD_OFFSET_3] = reserved;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          HandshakeReqMsg& message) noexcept -> bool
        {
            if (!bitsOnly(data[PAYLOAD_OFFSET_1], raw(HostCapabilities::AllKnown)) ||
                data[PAYLOAD_OFFSET_2] != 0U || data[PAYLOAD_OFFSET_3] != 0U) {
                return false;
            }
            message.protocolVersion = data[PAYLOAD_OFFSET_0];
            message.hostCapabilities = static_cast<HostCapabilities>(data[PAYLOAD_OFFSET_1]);
            message.sessionFlags = data[PAYLOAD_OFFSET_2];
            message.reserved = data[PAYLOAD_OFFSET_3];
            return true;
        }
    };

    struct HandshakeRespMsg final
    {
        static constexpr auto WIRE_SIZE{ 12U };
        static constexpr auto MSG_TYPE{ MsgType::HandshakeResp };
        std::uint8_t protocolVersion{ PROTOCOL_VERSION };
        McuCapabilities capabilities{ McuCapabilities::None };
        std::uint8_t fwMajor{ 0U };
        std::uint8_t fwMinor{ 0U };
        std::uint16_t fwPatch{ 0U };
        SystemState systemState{ SystemState::Boot };
        std::uint8_t reserved{ 0U };
        FaultFlags faultFlags{ FaultFlags::None };
        std::uint16_t heartbeatTimeoutMs{ DEFAULT_HOST_LOSS_TIMEOUT_MS };
        [[nodiscard]] constexpr auto operator==(const HandshakeRespMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (protocolVersion != PROTOCOL_VERSION ||
                !bitsOnly(raw(capabilities), raw(McuCapabilities::AllKnown)) ||
                !isKnownEnum<SystemState>(raw(systemState)) || reserved != 0U ||
                !bitsOnly(raw(faultFlags), raw(FaultFlags::AllKnown)) ||
                heartbeatTimeoutMs != DEFAULT_HOST_LOSS_TIMEOUT_MS) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = protocolVersion;
            data[PAYLOAD_OFFSET_1] = raw(capabilities);
            data[PAYLOAD_OFFSET_2] = fwMajor;
            data[PAYLOAD_OFFSET_3] = fwMinor;
            writeU16(data, PAYLOAD_OFFSET_4, fwPatch);
            data[PAYLOAD_OFFSET_6] = raw(systemState);
            data[PAYLOAD_OFFSET_7] = reserved;
            writeU16(data, PAYLOAD_OFFSET_8, raw(faultFlags));
            writeU16(data, PAYLOAD_OFFSET_10, heartbeatTimeoutMs);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          HandshakeRespMsg& message) noexcept -> bool
        {
            if (data[PAYLOAD_OFFSET_0] != PROTOCOL_VERSION ||
                !bitsOnly(data[PAYLOAD_OFFSET_1], raw(McuCapabilities::AllKnown)) ||
                !isKnownEnum<SystemState>(data[PAYLOAD_OFFSET_6]) || data[PAYLOAD_OFFSET_7] != 0U ||
                !bitsOnly(readU16(data, PAYLOAD_OFFSET_8), raw(FaultFlags::AllKnown)) ||
                readU16(data, PAYLOAD_OFFSET_10) != DEFAULT_HOST_LOSS_TIMEOUT_MS) {
                return false;
            }
            message.protocolVersion = data[PAYLOAD_OFFSET_0];
            message.capabilities = static_cast<McuCapabilities>(data[PAYLOAD_OFFSET_1]);
            message.fwMajor = data[PAYLOAD_OFFSET_2];
            message.fwMinor = data[PAYLOAD_OFFSET_3];
            message.fwPatch = readU16(data, PAYLOAD_OFFSET_4);
            message.systemState = static_cast<SystemState>(data[PAYLOAD_OFFSET_6]);
            message.reserved = data[PAYLOAD_OFFSET_7];
            message.faultFlags = static_cast<FaultFlags>(readU16(data, PAYLOAD_OFFSET_8));
            message.heartbeatTimeoutMs = readU16(data, PAYLOAD_OFFSET_10);
            return true;
        }
    };

    struct HeartbeatMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::Heartbeat };
        std::uint32_t hostUptimeMs{ 0U };
        [[nodiscard]] constexpr auto operator==(const HeartbeatMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            writeU32(data, PAYLOAD_OFFSET_0, hostUptimeMs);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          HeartbeatMsg& message) noexcept -> bool
        {
            message.hostUptimeMs = readU32(data, 0U);
            return true;
        }
    };

    struct HomeAllMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::HomeAll };
        std::uint16_t timeoutMs{ 0U };
        std::uint8_t flags{ 0U };
        std::uint8_t reserved{ 0U };
        [[nodiscard]] constexpr auto operator==(const HomeAllMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (flags != 0U || reserved != 0U) {
                return false;
            }
            writeU16(data, PAYLOAD_OFFSET_0, timeoutMs);
            data[PAYLOAD_OFFSET_2] = flags;
            data[PAYLOAD_OFFSET_3] = reserved;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          HomeAllMsg& message) noexcept -> bool
        {
            if (data[PAYLOAD_OFFSET_2] != 0U || data[PAYLOAD_OFFSET_3] != 0U) {
                return false;
            }
            message.timeoutMs = readU16(data, 0U);
            message.flags = data[PAYLOAD_OFFSET_2];
            message.reserved = data[PAYLOAD_OFFSET_3];
            return true;
        }
    };

    struct MoveToMsg final
    {
        static constexpr auto WIRE_SIZE{ 12U };
        static constexpr auto MSG_TYPE{ MsgType::MoveTo };
        std::int32_t turntableMdeg{ 0 };
        std::int32_t tiltMdeg{ 0 };
        std::uint16_t settleMs{ 0U };
        std::uint8_t moveFlags{ 0U };
        std::uint8_t reserved{ 0U };
        [[nodiscard]] constexpr auto operator==(const MoveToMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (turntableMdeg < TURNTABLE_MIN_MDEG || turntableMdeg > TURNTABLE_MAX_MDEG ||
                tiltMdeg < TILT_MIN_MDEG || tiltMdeg > TILT_MAX_MDEG || settleMs > MAX_SETTLE_MS ||
                moveFlags != 0U || reserved != 0U) {
                return false;
            }
            writeI32(data, PAYLOAD_OFFSET_0, turntableMdeg);
            writeI32(data, PAYLOAD_OFFSET_4, tiltMdeg);
            writeU16(data, PAYLOAD_OFFSET_8, settleMs);
            data[PAYLOAD_OFFSET_10] = moveFlags;
            data[PAYLOAD_OFFSET_11] = reserved;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          MoveToMsg& message) noexcept -> bool
        {
            message.turntableMdeg = readI32(data, PAYLOAD_OFFSET_0);
            message.tiltMdeg = readI32(data, PAYLOAD_OFFSET_4);
            message.settleMs = readU16(data, PAYLOAD_OFFSET_8);
            message.moveFlags = data[PAYLOAD_OFFSET_10];
            message.reserved = data[PAYLOAD_OFFSET_11];
            return message.turntableMdeg >= TURNTABLE_MIN_MDEG &&
                   message.turntableMdeg <= TURNTABLE_MAX_MDEG && message.tiltMdeg >= TILT_MIN_MDEG &&
                   message.tiltMdeg <= TILT_MAX_MDEG && message.settleMs <= MAX_SETTLE_MS &&
                   message.moveFlags == 0U && message.reserved == 0U;
        }
    };

    struct SetLedMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::SetLed };
        std::uint16_t pwmPermille{ 0U };
        std::uint16_t reserved{ 0U };
        [[nodiscard]] constexpr auto operator==(const SetLedMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (pwmPermille > MAX_PWM_PERMILLE || reserved != 0U) {
                return false;
            }
            writeU16(data, PAYLOAD_OFFSET_0, pwmPermille);
            writeU16(data, PAYLOAD_OFFSET_2, reserved);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          SetLedMsg& message) noexcept -> bool
        {
            message.pwmPermille = readU16(data, 0U);
            message.reserved = readU16(data, PAYLOAD_OFFSET_2);
            return message.pwmPermille <= MAX_PWM_PERMILLE && message.reserved == 0U;
        }
    };

    struct EmergencyStopMsg final
    {
        static constexpr auto WIRE_SIZE{ 2U };
        static constexpr auto MSG_TYPE{ MsgType::EmergencyStop };
        StopReason reason{ StopReason::HostCommand };
        std::uint8_t latchSoftwareFault{ 0U };
        [[nodiscard]] constexpr auto operator==(const EmergencyStopMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<StopReason>(raw(reason)) || latchSoftwareFault > BOOLEAN_U8_MAX) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(reason);
            data[PAYLOAD_OFFSET_1] = latchSoftwareFault;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          EmergencyStopMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<StopReason>(data[PAYLOAD_OFFSET_0]) || data[PAYLOAD_OFFSET_1] > BOOLEAN_U8_MAX) {
                return false;
            }
            message.reason = static_cast<StopReason>(data[PAYLOAD_OFFSET_0]);
            message.latchSoftwareFault = data[PAYLOAD_OFFSET_1];
            return true;
        }
    };

    struct ClearFaultsMsg final
    {
        static constexpr auto WIRE_SIZE{ 2U };
        static constexpr auto MSG_TYPE{ MsgType::ClearFaults };
        FaultFlags faultMask{ FaultFlags::None };
        [[nodiscard]] constexpr auto operator==(const ClearFaultsMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!bitsOnly(raw(faultMask), raw(FaultFlags::AllKnown))) {
                return false;
            }
            writeU16(data, PAYLOAD_OFFSET_0, raw(faultMask));
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          ClearFaultsMsg& message) noexcept -> bool
        {
            const auto value{ readU16(data, 0U) };
            if (!bitsOnly(value, raw(FaultFlags::AllKnown))) {
                return false;
            }
            message.faultMask = static_cast<FaultFlags>(value);
            return true;
        }
    };

    struct GetStatusMsg final
    {
        static constexpr auto WIRE_SIZE{ 0U };
        static constexpr auto MSG_TYPE{ MsgType::GetStatus };
        [[nodiscard]] constexpr auto operator==(const GetStatusMsg&) const noexcept -> bool = default;
        [[nodiscard]] static constexpr auto encodePayload(std::span<std::uint8_t> data) noexcept -> bool
        {
            (void)data;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          GetStatusMsg& message) noexcept -> bool
        {
            (void)data;
            (void)message;
            return true;
        }
    };

    struct MotionReadyMsg final
    {
        static constexpr auto WIRE_SIZE{ 12U };
        static constexpr auto MSG_TYPE{ MsgType::MotionReady };
        std::int32_t actualTurntableMdeg{ 0 };
        std::int32_t actualTiltMdeg{ 0 };
        std::uint16_t commandSeq{ 0U };
        std::uint8_t motionFlags{ 0U };
        std::uint8_t reserved{ 0U };
        [[nodiscard]] constexpr auto operator==(const MotionReadyMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (commandSeq == 0U || !bitsOnly(motionFlags, MOTION_FLAGS_KNOWN_MASK) || reserved != 0U) {
                return false;
            }
            writeI32(data, PAYLOAD_OFFSET_0, actualTurntableMdeg);
            writeI32(data, PAYLOAD_OFFSET_4, actualTiltMdeg);
            writeU16(data, PAYLOAD_OFFSET_8, commandSeq);
            data[PAYLOAD_OFFSET_10] = motionFlags;
            data[PAYLOAD_OFFSET_11] = reserved;
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          MotionReadyMsg& message) noexcept -> bool
        {
            if (readU16(data, PAYLOAD_OFFSET_8) == 0U ||
                !bitsOnly(data[PAYLOAD_OFFSET_10], MOTION_FLAGS_KNOWN_MASK) ||
                data[PAYLOAD_OFFSET_11] != 0U) {
                return false;
            }
            message.actualTurntableMdeg = readI32(data, 0U);
            message.actualTiltMdeg = readI32(data, PAYLOAD_OFFSET_4);
            message.commandSeq = readU16(data, PAYLOAD_OFFSET_8);
            message.motionFlags = data[PAYLOAD_OFFSET_10];
            message.reserved = data[PAYLOAD_OFFSET_11];
            return true;
        }
    };

    struct StatusRespMsg final
    {
        static constexpr auto WIRE_SIZE{ 18U };
        static constexpr auto MSG_TYPE{ MsgType::StatusResp };
        SystemState systemState{ SystemState::Boot };
        LimitFlags limitFlags{ LimitFlags::None };
        FaultFlags faultFlags{ FaultFlags::None };
        std::int32_t actualTurntableMdeg{ 0 };
        std::int32_t actualTiltMdeg{ 0 };
        std::int16_t mcuTempDeciC{ 0 };
        std::uint16_t ledPwmPermille{ 0U };
        std::uint16_t lastMotionSeq{ 0U };
        [[nodiscard]] constexpr auto operator==(const StatusRespMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<SystemState>(raw(systemState)) ||
                !bitsOnly(raw(limitFlags), raw(LimitFlags::AllKnown)) ||
                !bitsOnly(raw(faultFlags), raw(FaultFlags::AllKnown)) || ledPwmPermille > MAX_PWM_PERMILLE) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(systemState);
            data[PAYLOAD_OFFSET_1] = raw(limitFlags);
            writeU16(data, PAYLOAD_OFFSET_2, raw(faultFlags));
            writeI32(data, PAYLOAD_OFFSET_4, actualTurntableMdeg);
            writeI32(data, PAYLOAD_OFFSET_8, actualTiltMdeg);
            writeI16(data, PAYLOAD_OFFSET_12, mcuTempDeciC);
            writeU16(data, PAYLOAD_OFFSET_14, ledPwmPermille);
            writeU16(data, PAYLOAD_OFFSET_16, lastMotionSeq);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          StatusRespMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<SystemState>(data[PAYLOAD_OFFSET_0]) ||
                !bitsOnly(data[PAYLOAD_OFFSET_1], raw(LimitFlags::AllKnown)) ||
                !bitsOnly(readU16(data, PAYLOAD_OFFSET_2), raw(FaultFlags::AllKnown)) ||
                readU16(data, PAYLOAD_OFFSET_14) > MAX_PWM_PERMILLE) {
                return false;
            }
            message.systemState = static_cast<SystemState>(data[PAYLOAD_OFFSET_0]);
            message.limitFlags = static_cast<LimitFlags>(data[PAYLOAD_OFFSET_1]);
            message.faultFlags = static_cast<FaultFlags>(readU16(data, PAYLOAD_OFFSET_2));
            message.actualTurntableMdeg = readI32(data, PAYLOAD_OFFSET_4);
            message.actualTiltMdeg = readI32(data, PAYLOAD_OFFSET_8);
            message.mcuTempDeciC = readI16(data, PAYLOAD_OFFSET_12);
            message.ledPwmPermille = readU16(data, PAYLOAD_OFFSET_14);
            message.lastMotionSeq = readU16(data, PAYLOAD_OFFSET_16);
            return true;
        }
    };

    struct SetUiStatusMsg final
    {
        static constexpr auto WIRE_SIZE{ 48U };
        static constexpr auto MSG_TYPE{ MsgType::SetUiStatus };
        UiScreenMode screenMode{ UiScreenMode::Boot };
        PcLinkFlags linkFlags{ PcLinkFlags::None };
        std::array<std::uint8_t, IPV4_SIZE> usbIpv4{};
        std::array<std::uint8_t, IPV4_SIZE> lanIpv4{};
        std::uint8_t scanProgressPct{ PROGRESS_NOT_APPLICABLE };
        std::uint8_t reserved{ 0U };
        std::uint16_t completedViews{ 0U };
        std::uint16_t totalViews{ 0U };
        std::array<char, UI_STATUS_TEXT_SIZE> statusText{};
        [[nodiscard]] constexpr auto operator==(const SetUiStatusMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<UiScreenMode>(raw(screenMode)) ||
                !bitsOnly(raw(linkFlags), raw(PcLinkFlags::AllKnown)) ||
                (scanProgressPct > MAX_PROGRESS_PERCENT && scanProgressPct != PROGRESS_NOT_APPLICABLE) ||
                reserved != 0U) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(screenMode);
            data[PAYLOAD_OFFSET_1] = raw(linkFlags);
            for (std::size_t index{ 0U }; index < usbIpv4.size(); ++index) {
                data[PAYLOAD_OFFSET_2 + index] = usbIpv4[index];
                data[PAYLOAD_OFFSET_6 + index] = lanIpv4[index];
            }
            data[PAYLOAD_OFFSET_10] = scanProgressPct;
            data[PAYLOAD_OFFSET_11] = reserved;
            writeU16(data, PAYLOAD_OFFSET_12, completedViews);
            writeU16(data, PAYLOAD_OFFSET_14, totalViews);
            writePrintableAscii(data, PAYLOAD_OFFSET_16, statusText);
            auto scratch{ statusText };
            auto wire{ std::span<const std::uint8_t>{ data }.subspan(PAYLOAD_OFFSET_16,
                                                                     UI_STATUS_TEXT_SIZE) };
            return readPrintableAscii(wire, PAYLOAD_OFFSET_0, scratch);
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          SetUiStatusMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<UiScreenMode>(data[PAYLOAD_OFFSET_0]) ||
                !bitsOnly(data[PAYLOAD_OFFSET_1], raw(PcLinkFlags::AllKnown)) ||
                (data[PAYLOAD_OFFSET_10] > MAX_PROGRESS_PERCENT &&
                 data[PAYLOAD_OFFSET_10] != PROGRESS_NOT_APPLICABLE) ||
                data[PAYLOAD_OFFSET_11] != 0U ||
                !readPrintableAscii(data, PAYLOAD_OFFSET_16, message.statusText)) {
                return false;
            }
            message.screenMode = static_cast<UiScreenMode>(data[PAYLOAD_OFFSET_0]);
            message.linkFlags = static_cast<PcLinkFlags>(data[PAYLOAD_OFFSET_1]);
            for (std::size_t index{ 0U }; index < message.usbIpv4.size(); ++index) {
                message.usbIpv4[index] = data[PAYLOAD_OFFSET_2 + index];
                message.lanIpv4[index] = data[PAYLOAD_OFFSET_6 + index];
            }
            message.scanProgressPct = data[PAYLOAD_OFFSET_10];
            message.reserved = data[PAYLOAD_OFFSET_11];
            message.completedViews = readU16(data, PAYLOAD_OFFSET_12);
            message.totalViews = readU16(data, PAYLOAD_OFFSET_14);
            return true;
        }
    };

    struct SetPairingPromptMsg final
    {
        static constexpr auto WIRE_SIZE{ 42U };
        static constexpr auto MSG_TYPE{ MsgType::SetPairingPrompt };
        PairingPromptAction action{ PairingPromptAction::Dismiss };
        std::uint8_t reserved{ 0U };
        std::uint16_t pairingRequestId{ 0U };
        std::array<std::uint8_t, IPV4_SIZE> clientIpv4{};
        std::array<char, VERIFICATION_CODE_SIZE> verificationCode{};
        std::array<char, CLIENT_LABEL_SIZE> clientLabel{};
        std::uint16_t timeoutSec{ 0U };
        [[nodiscard]] constexpr auto operator==(const SetPairingPromptMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<PairingPromptAction>(raw(action)) || reserved != 0U ||
                (action == PairingPromptAction::Show && timeoutSec == 0U)) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(action);
            data[PAYLOAD_OFFSET_1] = reserved;
            writeU16(data, PAYLOAD_OFFSET_2, pairingRequestId);
            for (std::size_t index{ 0U }; index < clientIpv4.size(); ++index) {
                data[4U + index] = clientIpv4[index];
            }
            writePrintableAscii(data, PAYLOAD_OFFSET_8, verificationCode);
            writePrintableAscii(data, PAYLOAD_OFFSET_16, clientLabel);
            writeU16(data, PAYLOAD_OFFSET_40, timeoutSec);
            auto verificationScratch{ verificationCode };
            auto labelScratch{ clientLabel };
            const auto wire{ std::span<const std::uint8_t>{ data } };
            return readPrintableAscii(wire, PAYLOAD_OFFSET_8, verificationScratch) &&
                   readPrintableAscii(wire, PAYLOAD_OFFSET_16, labelScratch);
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          SetPairingPromptMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<PairingPromptAction>(data[PAYLOAD_OFFSET_0]) || data[PAYLOAD_OFFSET_1] != 0U ||
                (static_cast<PairingPromptAction>(data[PAYLOAD_OFFSET_0]) == PairingPromptAction::Show &&
                 readU16(data, PAYLOAD_OFFSET_40) == 0U) ||
                !readPrintableAscii(data, PAYLOAD_OFFSET_8, message.verificationCode) ||
                !readPrintableAscii(data, PAYLOAD_OFFSET_16, message.clientLabel)) {
                return false;
            }
            message.action = static_cast<PairingPromptAction>(data[PAYLOAD_OFFSET_0]);
            message.reserved = data[PAYLOAD_OFFSET_1];
            message.pairingRequestId = readU16(data, PAYLOAD_OFFSET_2);
            for (std::size_t index{ 0U }; index < message.clientIpv4.size(); ++index) {
                message.clientIpv4[index] = data[4U + index];
            }
            message.timeoutSec = readU16(data, PAYLOAD_OFFSET_40);
            return true;
        }
    };

    struct UiEventMsg final
    {
        static constexpr auto WIRE_SIZE{ 8U };
        static constexpr auto MSG_TYPE{ MsgType::UiEvent };
        UiEventType eventType{ UiEventType::ButtonPress };
        UiControlId controlId{ UiControlId::Select };
        std::int16_t rotaryDelta{ 0 };
        std::uint16_t pairingRequestId{ 0U };
        std::uint16_t reserved{ 0U };
        [[nodiscard]] constexpr auto operator==(const UiEventMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            const auto pairingEvent{ eventType == UiEventType::PairingAccepted ||
                                     eventType == UiEventType::PairingRejected };
            if (!isKnownEnum<UiEventType>(raw(eventType)) || !isKnownEnum<UiControlId>(raw(controlId)) ||
                reserved != 0U || (eventType != UiEventType::RotaryDelta && rotaryDelta != 0) ||
                (!pairingEvent && pairingRequestId != 0U)) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(eventType);
            data[PAYLOAD_OFFSET_1] = raw(controlId);
            writeI16(data, PAYLOAD_OFFSET_2, rotaryDelta);
            writeU16(data, PAYLOAD_OFFSET_4, pairingRequestId);
            writeU16(data, PAYLOAD_OFFSET_6, reserved);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          UiEventMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<UiEventType>(data[PAYLOAD_OFFSET_0]) ||
                !isKnownEnum<UiControlId>(data[PAYLOAD_OFFSET_1]) || readU16(data, PAYLOAD_OFFSET_6) != 0U) {
                return false;
            }
            message.eventType = static_cast<UiEventType>(data[PAYLOAD_OFFSET_0]);
            message.controlId = static_cast<UiControlId>(data[PAYLOAD_OFFSET_1]);
            message.rotaryDelta = readI16(data, PAYLOAD_OFFSET_2);
            message.pairingRequestId = readU16(data, PAYLOAD_OFFSET_4);
            message.reserved = readU16(data, PAYLOAD_OFFSET_6);
            const auto pairingEvent{ message.eventType == UiEventType::PairingAccepted ||
                                     message.eventType == UiEventType::PairingRejected };
            return (message.eventType == UiEventType::RotaryDelta || message.rotaryDelta == 0) &&
                   (pairingEvent || message.pairingRequestId == 0U);
        }
    };

    struct ShutdownReqMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::ShutdownReq };
        ShutdownReason reason{ ShutdownReason::PowerButtonPress };
        std::uint8_t reserved{ 0U };
        std::uint16_t gracePeriodMs{ DEFAULT_SHUTDOWN_GRACE_MS };
        [[nodiscard]] constexpr auto operator==(const ShutdownReqMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<ShutdownReason>(raw(reason)) || reserved != 0U) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(reason);
            data[PAYLOAD_OFFSET_1] = reserved;
            writeU16(data, PAYLOAD_OFFSET_2, gracePeriodMs);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          ShutdownReqMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<ShutdownReason>(data[PAYLOAD_OFFSET_0]) || data[PAYLOAD_OFFSET_1] != 0U) {
                return false;
            }
            message.reason = static_cast<ShutdownReason>(data[PAYLOAD_OFFSET_0]);
            message.reserved = data[PAYLOAD_OFFSET_1];
            message.gracePeriodMs = readU16(data, PAYLOAD_OFFSET_2);
            return true;
        }
    };

    struct ShutdownAckMsg final
    {
        static constexpr auto WIRE_SIZE{ 4U };
        static constexpr auto MSG_TYPE{ MsgType::ShutdownAck };
        ShutdownAckStatus status{ ShutdownAckStatus::Rejected };
        std::uint8_t reserved{ 0U };
        std::uint16_t estimatedPowerOffMs{ 0U };
        [[nodiscard]] constexpr auto operator==(const ShutdownAckMsg&) const noexcept -> bool = default;
        [[nodiscard]] constexpr auto encodePayload(std::span<std::uint8_t> data) const noexcept -> bool
        {
            if (!isKnownEnum<ShutdownAckStatus>(raw(status)) || reserved != 0U) {
                return false;
            }
            data[PAYLOAD_OFFSET_0] = raw(status);
            data[PAYLOAD_OFFSET_1] = reserved;
            writeU16(data, PAYLOAD_OFFSET_2, estimatedPowerOffMs);
            return true;
        }
        [[nodiscard]] static constexpr auto decodePayload(std::span<const std::uint8_t> data,
                                                          ShutdownAckMsg& message) noexcept -> bool
        {
            if (!isKnownEnum<ShutdownAckStatus>(data[PAYLOAD_OFFSET_0]) || data[PAYLOAD_OFFSET_1] != 0U) {
                return false;
            }
            message.status = static_cast<ShutdownAckStatus>(data[PAYLOAD_OFFSET_0]);
            message.reserved = data[PAYLOAD_OFFSET_1];
            message.estimatedPowerOffMs = readU16(data, PAYLOAD_OFFSET_2);
            return true;
        }
    };

    using Nop = NopMsg;
    using Idle = IdleMsg;
    using Ack = AckMsg;
    using Nack = NackMsg;
    using HandshakeReq = HandshakeReqMsg;
    using HandshakeResp = HandshakeRespMsg;
    using Heartbeat = HeartbeatMsg;
    using HomeAll = HomeAllMsg;
    using MoveTo = MoveToMsg;
    using SetLed = SetLedMsg;
    using EmergencyStop = EmergencyStopMsg;
    using ClearFaults = ClearFaultsMsg;
    using GetStatus = GetStatusMsg;
    using MotionReady = MotionReadyMsg;
    using StatusResp = StatusRespMsg;
    using SetUiStatus = SetUiStatusMsg;
    using SetPairingPrompt = SetPairingPromptMsg;
    using UiEvent = UiEventMsg;
    using ShutdownReq = ShutdownReqMsg;
    using ShutdownAck = ShutdownAckMsg;

#define SVX_PROTOCOL_ASSERT_MESSAGE(Message, Type, Size)                                                     \
    static_assert(expectedPayloadLength(Type) == Message::WIRE_SIZE);                                        \
    static_assert(std::is_trivially_copyable_v<Message>);                                                    \
    static_assert(Message::WIRE_SIZE <= MAX_PAYLOAD_SIZE);                                                   \
    static_assert(sizeof(Message) == (Size))

    SVX_PROTOCOL_ASSERT_MESSAGE(NopMsg, MsgType::Nop, 1U);
    SVX_PROTOCOL_ASSERT_MESSAGE(IdleMsg, MsgType::Idle, 1U);
    SVX_PROTOCOL_ASSERT_MESSAGE(AckMsg, MsgType::Ack, 2U);
    SVX_PROTOCOL_ASSERT_MESSAGE(NackMsg, MsgType::Nack, 4U);
    SVX_PROTOCOL_ASSERT_MESSAGE(HandshakeReqMsg, MsgType::HandshakeReq, 4U);
    SVX_PROTOCOL_ASSERT_MESSAGE(HandshakeRespMsg, MsgType::HandshakeResp, 12U);
    SVX_PROTOCOL_ASSERT_MESSAGE(HeartbeatMsg, MsgType::Heartbeat, 4U);
    SVX_PROTOCOL_ASSERT_MESSAGE(HomeAllMsg, MsgType::HomeAll, 4U);
    SVX_PROTOCOL_ASSERT_MESSAGE(MoveToMsg, MsgType::MoveTo, 12U);
    SVX_PROTOCOL_ASSERT_MESSAGE(SetLedMsg, MsgType::SetLed, 4U);
    SVX_PROTOCOL_ASSERT_MESSAGE(EmergencyStopMsg, MsgType::EmergencyStop, 2U);
    SVX_PROTOCOL_ASSERT_MESSAGE(ClearFaultsMsg, MsgType::ClearFaults, 2U);
    SVX_PROTOCOL_ASSERT_MESSAGE(GetStatusMsg, MsgType::GetStatus, 1U);
    SVX_PROTOCOL_ASSERT_MESSAGE(MotionReadyMsg, MsgType::MotionReady, 12U);
    SVX_PROTOCOL_ASSERT_MESSAGE(StatusRespMsg, MsgType::StatusResp, 20U);
    SVX_PROTOCOL_ASSERT_MESSAGE(SetUiStatusMsg, MsgType::SetUiStatus, 48U);
    SVX_PROTOCOL_ASSERT_MESSAGE(SetPairingPromptMsg, MsgType::SetPairingPrompt, 42U);
    SVX_PROTOCOL_ASSERT_MESSAGE(UiEventMsg, MsgType::UiEvent, 8U);
    SVX_PROTOCOL_ASSERT_MESSAGE(ShutdownReqMsg, MsgType::ShutdownReq, 4U);
    SVX_PROTOCOL_ASSERT_MESSAGE(ShutdownAckMsg, MsgType::ShutdownAck, 4U);

#undef SVX_PROTOCOL_ASSERT_MESSAGE

    union DecodedMessageValue {
        NopMsg nop;
        IdleMsg idle;
        AckMsg ack;
        NackMsg nack;
        HandshakeReqMsg handshakeReq;
        HandshakeRespMsg handshakeResp;
        HeartbeatMsg heartbeat;
        HomeAllMsg homeAll;
        MoveToMsg moveTo;
        SetLedMsg setLed;
        EmergencyStopMsg emergencyStop;
        ClearFaultsMsg clearFaults;
        GetStatusMsg getStatus;
        MotionReadyMsg motionReady;
        StatusRespMsg statusResp;
        SetUiStatusMsg setUiStatus;
        SetPairingPromptMsg setPairingPrompt;
        UiEventMsg uiEvent;
        ShutdownReqMsg shutdownReq;
        ShutdownAckMsg shutdownAck;
    };

    struct DecodedMessage final
    {
        MsgType type{ MsgType::Idle };
        DecodedMessageValue value{ .idle = IdleMsg{} };

        template<typename TMessage>
        [[nodiscard]] constexpr auto as() const noexcept -> const TMessage*
        {
            return type == TMessage::MSG_TYPE ? reinterpretMember<TMessage>() : nullptr;
        }

        template<typename TMessage>
        [[nodiscard]] constexpr auto as() noexcept -> TMessage*
        {
            return type == TMessage::MSG_TYPE ? reinterpretMember<TMessage>() : nullptr;
        }

        template<typename TMessage>
        constexpr void set(const TMessage& message) noexcept
        {
            // NOLINTBEGIN(cppcoreguidelines-pro-type-union-access) -- Direct member selection
            // intentionally starts the corresponding active union member lifetime.
            if constexpr (std::is_same_v<TMessage, NopMsg>) {
                value.nop = message;
            }
            else if constexpr (std::is_same_v<TMessage, IdleMsg>) {
                value.idle = message;
            }
            else if constexpr (std::is_same_v<TMessage, AckMsg>) {
                value.ack = message;
            }
            else if constexpr (std::is_same_v<TMessage, NackMsg>) {
                value.nack = message;
            }
            else if constexpr (std::is_same_v<TMessage, HandshakeReqMsg>) {
                value.handshakeReq = message;
            }
            else if constexpr (std::is_same_v<TMessage, HandshakeRespMsg>) {
                value.handshakeResp = message;
            }
            else if constexpr (std::is_same_v<TMessage, HeartbeatMsg>) {
                value.heartbeat = message;
            }
            else if constexpr (std::is_same_v<TMessage, HomeAllMsg>) {
                value.homeAll = message;
            }
            else if constexpr (std::is_same_v<TMessage, MoveToMsg>) {
                value.moveTo = message;
            }
            else if constexpr (std::is_same_v<TMessage, SetLedMsg>) {
                value.setLed = message;
            }
            else if constexpr (std::is_same_v<TMessage, EmergencyStopMsg>) {
                value.emergencyStop = message;
            }
            else if constexpr (std::is_same_v<TMessage, ClearFaultsMsg>) {
                value.clearFaults = message;
            }
            else if constexpr (std::is_same_v<TMessage, GetStatusMsg>) {
                value.getStatus = message;
            }
            else if constexpr (std::is_same_v<TMessage, MotionReadyMsg>) {
                value.motionReady = message;
            }
            else if constexpr (std::is_same_v<TMessage, StatusRespMsg>) {
                value.statusResp = message;
            }
            else if constexpr (std::is_same_v<TMessage, SetUiStatusMsg>) {
                value.setUiStatus = message;
            }
            else if constexpr (std::is_same_v<TMessage, SetPairingPromptMsg>) {
                value.setPairingPrompt = message;
            }
            else if constexpr (std::is_same_v<TMessage, UiEventMsg>) {
                value.uiEvent = message;
            }
            else if constexpr (std::is_same_v<TMessage, ShutdownReqMsg>) {
                value.shutdownReq = message;
            }
            else {
                value.shutdownAck = message;
            }
            // NOLINTEND(cppcoreguidelines-pro-type-union-access)
            type = TMessage::MSG_TYPE;
        }

        constexpr void reset() noexcept { set(IdleMsg{}); }

      private:
        // NOLINTBEGIN(cppcoreguidelines-pro-type-union-access) -- Checked discriminated union avoids
        // exception- and RTTI-bearing std::variant in the embedded protocol.
        template<typename TMessage>
        [[nodiscard]] constexpr auto reinterpretMember() const noexcept -> const TMessage*
        {
            if constexpr (std::is_same_v<TMessage, NopMsg>) {
                return &value.nop;
            }
            else if constexpr (std::is_same_v<TMessage, IdleMsg>) {
                return &value.idle;
            }
            else if constexpr (std::is_same_v<TMessage, AckMsg>) {
                return &value.ack;
            }
            else if constexpr (std::is_same_v<TMessage, NackMsg>) {
                return &value.nack;
            }
            else if constexpr (std::is_same_v<TMessage, HandshakeReqMsg>) {
                return &value.handshakeReq;
            }
            else if constexpr (std::is_same_v<TMessage, HandshakeRespMsg>) {
                return &value.handshakeResp;
            }
            else if constexpr (std::is_same_v<TMessage, HeartbeatMsg>) {
                return &value.heartbeat;
            }
            else if constexpr (std::is_same_v<TMessage, HomeAllMsg>) {
                return &value.homeAll;
            }
            else if constexpr (std::is_same_v<TMessage, MoveToMsg>) {
                return &value.moveTo;
            }
            else if constexpr (std::is_same_v<TMessage, SetLedMsg>) {
                return &value.setLed;
            }
            else if constexpr (std::is_same_v<TMessage, EmergencyStopMsg>) {
                return &value.emergencyStop;
            }
            else if constexpr (std::is_same_v<TMessage, ClearFaultsMsg>) {
                return &value.clearFaults;
            }
            else if constexpr (std::is_same_v<TMessage, GetStatusMsg>) {
                return &value.getStatus;
            }
            else if constexpr (std::is_same_v<TMessage, MotionReadyMsg>) {
                return &value.motionReady;
            }
            else if constexpr (std::is_same_v<TMessage, StatusRespMsg>) {
                return &value.statusResp;
            }
            else if constexpr (std::is_same_v<TMessage, SetUiStatusMsg>) {
                return &value.setUiStatus;
            }
            else if constexpr (std::is_same_v<TMessage, SetPairingPromptMsg>) {
                return &value.setPairingPrompt;
            }
            else if constexpr (std::is_same_v<TMessage, UiEventMsg>) {
                return &value.uiEvent;
            }
            else if constexpr (std::is_same_v<TMessage, ShutdownReqMsg>) {
                return &value.shutdownReq;
            }
            else {
                return &value.shutdownAck;
            }
        }

        template<typename TMessage>
        [[nodiscard]] constexpr auto reinterpretMember() noexcept -> TMessage*
        {
            return const_cast<TMessage*>(
              static_cast<const DecodedMessage&>(*this).template reinterpretMember<TMessage>());
        }
        // NOLINTEND(cppcoreguidelines-pro-type-union-access)
    };

    static_assert(std::is_trivially_copyable_v<DecodedMessage>);
    static_assert(MotionReadyMsg::WIRE_SIZE == PAYLOAD_LENGTH_12);
    static_assert(sizeof(MotionReadyMsg) == MotionReadyMsg::WIRE_SIZE);
} // namespace svx::firmware::protocol

#endif

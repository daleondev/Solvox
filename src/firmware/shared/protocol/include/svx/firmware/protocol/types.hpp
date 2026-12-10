#ifndef SVX_FIRMWARE_PROTOCOL_TYPES_HPP
#define SVX_FIRMWARE_PROTOCOL_TYPES_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace svx::firmware::protocol
{
    inline constexpr std::uint8_t PROTOCOL_VERSION{ 1U };
    inline constexpr std::size_t FRAME_MTU{ 64U };
    inline constexpr std::size_t HEADER_SIZE{ 10U };
    inline constexpr std::size_t FRAME_HEADER_SIZE{ HEADER_SIZE };
    inline constexpr std::size_t MAX_PAYLOAD_SIZE{ 52U };
    inline constexpr std::size_t CRC_SIZE{ 2U };
    inline constexpr std::size_t FRAME_CRC_SIZE{ CRC_SIZE };
    inline constexpr std::uint8_t MAGIC_S{ 0x53U };
    inline constexpr std::uint8_t MAGIC_X{ 0x58U };
    inline constexpr std::uint16_t FRAME_MAGIC{ 0x5853U };
    inline constexpr std::size_t FRAME_MAGIC_OFFSET{ 0U };
    inline constexpr std::size_t FRAME_VERSION_OFFSET{ 2U };
    inline constexpr std::size_t FRAME_MSG_TYPE_OFFSET{ 3U };
    inline constexpr std::size_t FRAME_FLAGS_OFFSET{ 4U };
    inline constexpr std::size_t FRAME_PAYLOAD_LENGTH_OFFSET{ 5U };
    inline constexpr std::size_t FRAME_SEQ_OFFSET{ 6U };
    inline constexpr std::size_t FRAME_ACK_SEQ_OFFSET{ 8U };
    inline constexpr std::size_t PAYLOAD_OFFSET_0{ 0U };
    inline constexpr std::size_t PAYLOAD_OFFSET_1{ 1U };
    inline constexpr std::size_t PAYLOAD_OFFSET_2{ 2U };
    inline constexpr std::size_t PAYLOAD_OFFSET_3{ 3U };
    inline constexpr std::size_t PAYLOAD_OFFSET_4{ 4U };
    inline constexpr std::size_t PAYLOAD_OFFSET_5{ 5U };
    inline constexpr std::size_t PAYLOAD_OFFSET_6{ 6U };
    inline constexpr std::size_t PAYLOAD_OFFSET_7{ 7U };
    inline constexpr std::size_t PAYLOAD_OFFSET_8{ 8U };
    inline constexpr std::size_t PAYLOAD_OFFSET_10{ 10U };
    inline constexpr std::size_t PAYLOAD_OFFSET_11{ 11U };
    inline constexpr std::size_t PAYLOAD_OFFSET_12{ 12U };
    inline constexpr std::size_t PAYLOAD_OFFSET_14{ 14U };
    inline constexpr std::size_t PAYLOAD_OFFSET_16{ 16U };
    inline constexpr std::size_t PAYLOAD_OFFSET_40{ 40U };
    inline constexpr std::size_t IPV4_SIZE{ 4U };
    inline constexpr std::size_t UI_STATUS_TEXT_SIZE{ 32U };
    inline constexpr std::size_t VERIFICATION_CODE_SIZE{ 8U };
    inline constexpr std::size_t CLIENT_LABEL_SIZE{ 24U };
    inline constexpr std::size_t BYTE_BITS{ 8U };
    inline constexpr std::size_t BITS_PER_CRC_TABLE_ENTRY{ 8U };
    inline constexpr std::uint32_t BYTE_MASK{ 0xFFU };
    inline constexpr std::uint32_t CRC_HIGH_BIT{ 0x8000U };
    inline constexpr std::size_t CRC_TABLE_SIZE{ 256U };
    inline constexpr std::size_t CRC_CHECK_SIZE{ 9U };
    inline constexpr std::uint8_t PRINTABLE_ASCII_MIN{ 0x20U };
    inline constexpr std::uint8_t PRINTABLE_ASCII_MAX{ 0x7EU };
    inline constexpr std::int32_t TURNTABLE_MIN_MDEG{ -360000 };
    inline constexpr std::int32_t TURNTABLE_MAX_MDEG{ 720000 };
    inline constexpr std::int32_t TILT_MIN_MDEG{ -45000 };
    inline constexpr std::int32_t TILT_MAX_MDEG{ 90000 };
    inline constexpr std::uint16_t MAX_SETTLE_MS{ 10000U };
    inline constexpr std::uint16_t MAX_PWM_PERMILLE{ 1000U };
    inline constexpr std::uint8_t MAX_PROGRESS_PERCENT{ 100U };
    inline constexpr std::uint8_t PROGRESS_NOT_APPLICABLE{ 0xFFU };
    inline constexpr std::uint8_t MOTION_FLAGS_KNOWN_MASK{ 0x03U };
    inline constexpr std::uint8_t BOOLEAN_U8_MAX{ 1U };
    inline constexpr std::uint8_t DEFAULT_STATUS_OFFSET{ 12U };
    inline constexpr std::uint16_t CRC16_CHECK_VALUE{ 0x29B1U };
    inline constexpr std::uint16_t SEQUENCE_MAX{ 0xFFFFU };
    inline constexpr std::size_t EXPECTED_FRAME_MTU{ 64U };
    inline constexpr std::size_t EXPECTED_HEADER_SIZE{ 10U };
    inline constexpr std::size_t EXPECTED_MAX_PAYLOAD_SIZE{ 52U };
    inline constexpr std::size_t PAYLOAD_LENGTH_8{ 8U };
    inline constexpr std::size_t PAYLOAD_LENGTH_12{ 12U };
    inline constexpr std::size_t PAYLOAD_LENGTH_18{ 18U };
    inline constexpr std::size_t PAYLOAD_LENGTH_42{ 42U };
    inline constexpr std::size_t PAYLOAD_LENGTH_48{ 48U };
    inline constexpr std::uint16_t DEFAULT_SHUTDOWN_GRACE_MS{ 15000U };

    inline constexpr std::uint16_t HEARTBEAT_PERIOD_MS{ 100U };
    inline constexpr std::uint16_t DEFAULT_HOST_LOSS_TIMEOUT_MS{ 500U };
    inline constexpr std::uint16_t MIN_CS_TO_CS_GAP_US{ 100U };
    inline constexpr std::uint16_t DATA_READY_REPLY_TIMEOUT_MS{ 100U };
    inline constexpr std::uint16_t COMMAND_REPLY_TIMEOUT_MS{ 50U };
    inline constexpr std::uint16_t MIN_DATA_READY_LOW_PULSE_US{ 5U };
    inline constexpr std::uint16_t SHUTDOWN_REQ_RETRANSMIT_MS{ 500U };

    static_assert(HEADER_SIZE + MAX_PAYLOAD_SIZE + CRC_SIZE == FRAME_MTU);
    static_assert(FRAME_MTU == EXPECTED_FRAME_MTU);
    static_assert(HEADER_SIZE == EXPECTED_HEADER_SIZE);
    static_assert(MAX_PAYLOAD_SIZE == EXPECTED_MAX_PAYLOAD_SIZE);
    static_assert(CRC_SIZE == 2U);

    using FrameBuffer = std::array<std::uint8_t, FRAME_MTU>;

    enum class FrameDirection : std::uint8_t
    {
        MasterToSlave = 0U,
        SlaveToMaster = 1U,
        Master = MasterToSlave,
        Slave = SlaveToMaster
    };

    enum class MsgType : std::uint8_t
    {
        Nop = 0x01U,
        Idle = 0x02U,
        Ack = 0x03U,
        Nack = 0x04U,
        HandshakeReq = 0x05U,
        HandshakeResp = 0x06U,
        Heartbeat = 0x07U,
        HomeAll = 0x10U,
        MoveTo = 0x11U,
        SetLed = 0x12U,
        EmergencyStop = 0x13U,
        ClearFaults = 0x14U,
        GetStatus = 0x15U,
        MotionReady = 0x20U,
        StatusResp = 0x21U,
        SetUiStatus = 0x30U,
        SetPairingPrompt = 0x31U,
        UiEvent = 0x32U,
        ShutdownReq = 0x40U,
        ShutdownAck = 0x41U
    };
    using MessageType = MsgType;

    enum class FrameFlags : std::uint8_t
    {
        None = 0x00U,
        AckValid = 0x01U,
        PendingEvent = 0x02U,
        AllKnown = 0x03U
    };

    enum class NackReason : std::uint8_t
    {
        BadCrc = 0x01U,
        UnsupportedVersion = 0x02U,
        BadLength = 0x03U,
        UnknownMessage = 0x04U,
        Busy = 0x05U,
        InvalidState = 0x06U,
        EStopActive = 0x07U,
        InvalidValue = 0x08U,
        BadMagic = 0x09U,
        InternalFault = 0x0AU
    };

    enum class SystemState : std::uint8_t
    {
        Boot = 0U,
        HandshakePending = 1U,
        Idle = 2U,
        Homing = 3U,
        Moving = 4U,
        Settling = 5U,
        Fault = 6U,
        ShuttingDown = 7U
    };

    enum class StopReason : std::uint8_t
    {
        HostCommand = 0U,
        EmergencyOperator = 1U,
        LimitSafety = 2U,
        HostLoss = 3U
    };

    enum class UiScreenMode : std::uint8_t
    {
        Boot = 0U,
        Ready = 1U,
        Scanning = 2U,
        Fault = 3U,
        Pairing = 4U,
        ShuttingDown = 5U
    };

    enum class UiEventType : std::uint8_t
    {
        ButtonPress = 0U,
        ButtonRelease = 1U,
        RotaryDelta = 2U,
        PairingAccepted = 3U,
        PairingRejected = 4U
    };

    enum class UiControlId : std::uint8_t
    {
        Select = 0U,
        Back = 1U,
        Rotary = 2U,
        PairingPrompt = 3U
    };

    enum class PairingPromptAction : std::uint8_t
    {
        Dismiss = 0U,
        Show = 1U
    };

    enum class ShutdownReason : std::uint8_t
    {
        PowerButtonPress = 0U,
        Reserved = 1U,
        WatchdogPowerPolicy = 2U,
        CriticalFault = 3U
    };

    enum class ShutdownAckStatus : std::uint8_t
    {
        Rejected = 0U,
        AcceptedPoweringOff = 1U,
        AcceptedSyncingFilesystems = 2U,
        Deferred = 3U
    };

    enum class HostCapabilities : std::uint8_t
    {
        None = 0x00U,
        CanDisplayPairingPrompt = 0x01U,
        AllKnown = 0x01U
    };

    enum class McuCapabilities : std::uint8_t
    {
        None = 0x00U,
        TurntableEncoder = 0x01U,
        TiltEncoder = 0x02U,
        OledUi = 0x04U,
        CleanPowerSequencer = 0x08U,
        AllKnown = 0x0FU
    };

    enum class FaultFlags : std::uint16_t
    {
        None = 0x0000U,
        HardwareEStop = 0x0001U,
        SoftwareEStop = 0x0002U,
        HostHeartbeatTimeout = 0x0004U,
        SpiError = 0x0008U,
        TurntableLimitOrHomeFault = 0x0010U,
        TiltLimitOrHomeFault = 0x0020U,
        EncoderFault = 0x0040U,
        MotorDriverFault = 0x0080U,
        WatchdogReset = 0x0100U,
        Overtemperature = 0x0200U,
        AllKnown = 0x03FFU
    };

    enum class LimitFlags : std::uint8_t
    {
        None = 0x00U,
        TurntableMinLimit = 0x01U,
        TurntableMaxLimit = 0x02U,
        TiltMinLimit = 0x04U,
        TiltMaxLimit = 0x08U,
        HardwareEStopAsserted = 0x10U,
        AllKnown = 0x1FU
    };

    enum class PcLinkFlags : std::uint8_t
    {
        None = 0x00U,
        UsbAvailable = 0x01U,
        LanAvailable = 0x02U,
        UsbClientConnected = 0x04U,
        LanClientConnected = 0x08U,
        ControlLeaseHeld = 0x10U,
        AllKnown = 0x1FU
    };

    enum class EncodeError : std::uint8_t
    {
        None = 0U,
        NullBuffer,
        WrongBufferSize,
        UnknownMsgType,
        InvalidHeader,
        InvalidPayload
    };

    enum class DecodeError : std::uint8_t
    {
        None = 0U,
        NullBuffer,
        TruncatedFrame,
        OversizedFrame,
        BadMagic,
        BadCrc,
        UnsupportedVersion,
        InvalidFlags,
        UnexpectedAckSeq,
        WrongDirection,
        UnknownMsgType,
        InvalidPayloadLength,
        NonZeroPadding,
        InvalidPayloadValue,
        DuplicateSeq
    };

    struct FrameHeader final
    {
        std::uint8_t protocolVersion{ PROTOCOL_VERSION };
        MsgType msgType{ MsgType::Nop };
        FrameFlags flags{ FrameFlags::None };
        std::uint16_t seq{ 0U };
        std::uint16_t ackSeq{ 0U };
        std::uint8_t payloadLength{ 0U };

        [[nodiscard]] constexpr auto operator==(const FrameHeader&) const noexcept -> bool = default;
    };

    template<typename Enum>
    [[nodiscard]] constexpr auto raw(Enum value) noexcept -> std::underlying_type_t<Enum>
    {
        return static_cast<std::underlying_type_t<Enum>>(value);
    }

    [[nodiscard]] constexpr auto flagsValue(FrameFlags flags) noexcept -> std::uint8_t
    {
        return static_cast<std::uint8_t>(raw(flags));
    }

    [[nodiscard]] constexpr auto hasFlag(FrameFlags flags, FrameFlags requested) noexcept -> bool
    {
        return (flagsValue(flags) & flagsValue(requested)) != 0U;
    }

    [[nodiscard]] constexpr auto operator|(FrameFlags lhs, FrameFlags rhs) noexcept -> FrameFlags
    {
        return static_cast<FrameFlags>(flagsValue(lhs) | flagsValue(rhs));
    }

    [[nodiscard]] constexpr auto operator&(FrameFlags lhs, FrameFlags rhs) noexcept -> FrameFlags
    {
        return static_cast<FrameFlags>(flagsValue(lhs) & flagsValue(rhs));
    }

    [[nodiscard]] constexpr auto nextSeq(std::uint16_t seq) noexcept -> std::uint16_t
    {
        return seq == SEQUENCE_MAX ? 1U : static_cast<std::uint16_t>(seq + 1U);
    }

    [[nodiscard]] constexpr auto expectedPayloadLength(MsgType msgType) noexcept -> std::size_t
    {
        switch (msgType) {
            case MsgType::Nop:
            case MsgType::Idle:
            case MsgType::GetStatus:
                return 0U;
            case MsgType::Ack:
            case MsgType::EmergencyStop:
            case MsgType::ClearFaults:
                return 2U;
            case MsgType::Nack:
            case MsgType::HandshakeReq:
            case MsgType::Heartbeat:
            case MsgType::HomeAll:
            case MsgType::SetLed:
            case MsgType::ShutdownReq:
            case MsgType::ShutdownAck:
                return 4U;
            case MsgType::UiEvent:
                return PAYLOAD_LENGTH_8;
            case MsgType::HandshakeResp:
            case MsgType::MoveTo:
            case MsgType::MotionReady:
                return PAYLOAD_LENGTH_12;
            case MsgType::StatusResp:
                return PAYLOAD_LENGTH_18;
            case MsgType::SetPairingPrompt:
                return PAYLOAD_LENGTH_42;
            case MsgType::SetUiStatus:
                return PAYLOAD_LENGTH_48;
        }
        return MAX_PAYLOAD_SIZE + 1U;
    }

    [[nodiscard]] constexpr auto isKnownMsgType(std::uint8_t value) noexcept -> bool
    {
        switch (static_cast<MsgType>(value)) {
            case MsgType::Nop:
            case MsgType::Idle:
            case MsgType::Ack:
            case MsgType::Nack:
            case MsgType::HandshakeReq:
            case MsgType::HandshakeResp:
            case MsgType::Heartbeat:
            case MsgType::HomeAll:
            case MsgType::MoveTo:
            case MsgType::SetLed:
            case MsgType::EmergencyStop:
            case MsgType::ClearFaults:
            case MsgType::GetStatus:
            case MsgType::MotionReady:
            case MsgType::StatusResp:
            case MsgType::SetUiStatus:
            case MsgType::SetPairingPrompt:
            case MsgType::UiEvent:
            case MsgType::ShutdownReq:
            case MsgType::ShutdownAck:
                return true;
        }
        return false;
    }

    [[nodiscard]] constexpr auto directionFor(MsgType msgType) noexcept -> FrameDirection
    {
        switch (msgType) {
            case MsgType::Nop:
            case MsgType::HandshakeReq:
            case MsgType::Heartbeat:
            case MsgType::HomeAll:
            case MsgType::MoveTo:
            case MsgType::SetLed:
            case MsgType::EmergencyStop:
            case MsgType::ClearFaults:
            case MsgType::GetStatus:
            case MsgType::SetUiStatus:
            case MsgType::SetPairingPrompt:
            case MsgType::ShutdownAck:
                return FrameDirection::MasterToSlave;
            case MsgType::Idle:
            case MsgType::Ack:
            case MsgType::Nack:
            case MsgType::HandshakeResp:
            case MsgType::MotionReady:
            case MsgType::StatusResp:
            case MsgType::UiEvent:
            case MsgType::ShutdownReq:
                return FrameDirection::SlaveToMaster;
        }
        return FrameDirection::SlaveToMaster;
    }
} // namespace svx::firmware::protocol

#endif

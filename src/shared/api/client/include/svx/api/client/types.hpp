#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,performance-enum-size)
// Enum underlying widths and constants exactly match explicit 16/32-bit wire fields.
namespace svx::api::client
{
    inline constexpr std::uint16_t API_VERSION_MAJOR{ 1U };
    inline constexpr std::uint16_t API_VERSION_MINOR{ 0U };
    inline constexpr std::uint16_t DEFAULT_TCP_PORT{ 47800U };
    inline constexpr std::uint32_t FRAME_MAGIC{ 0x44585653U };
    inline constexpr std::size_t HEADER_SIZE{ 24U };
    inline constexpr std::size_t WIRE_HEADER_SIZE{ HEADER_SIZE };
    inline constexpr std::uint32_t MAX_CONTROL_PAYLOAD_BYTES{ 64U * 1024U };
    inline constexpr std::uint32_t MAX_BULK_CHUNK_BYTES{ 256U * 1024U };
    inline constexpr std::uint32_t MAX_BULK_CHUNK_PAYLOAD_BYTES{ MAX_BULK_CHUNK_BYTES };
    inline constexpr std::uint32_t MAX_DESKTOP_LINK_BUFFER_BYTES{ 32U * 1024U * 1024U };
    inline constexpr std::uint64_t MAX_CAD_UPLOAD_BYTES{ 100ULL * 1024U * 1024U };
    inline constexpr std::uint64_t MAX_EXPORT_DOWNLOAD_BYTES{ 256ULL * 1024U * 1024U };
    inline constexpr std::uint32_t MAX_MESH_VERTICES{ 2'000'000U };
    inline constexpr std::uint32_t MAX_MESH_TRIANGLES{ 4'000'000U };
    inline constexpr std::uint64_t MAX_MESH_DOWNLOAD_BYTES{ 80'000'048ULL };
    inline constexpr std::uint32_t MAX_TCP_SESSIONS{ 4U };
    inline constexpr std::uint32_t PING_INTERVAL_MS{ 1000U };
    inline constexpr std::uint32_t SESSION_TIMEOUT_MS{ 5000U };

    enum class MessageType : std::uint16_t
    {
        Hello = 0x0001,
        HelloAck = 0x0002,
        PairingRequest = 0x0003,
        PairingResult = 0x0004,
        AuthResponse = 0x0005,
        AuthResult = 0x0006,
        Ping = 0x0007,
        Pong = 0x0008,
        AcquireControl = 0x0009,
        ReleaseControl = 0x000A,
        Nack = 0x000B,
        ShutdownNotice = 0x000C,
        StartScan = 0x0010,
        AbortScan = 0x0011,
        HomeAll = 0x0012,
        SetLed = 0x0013,
        RunCompare = 0x0014,
        SubscribePreview = 0x0015,
        CadUploadBegin = 0x0016,
        MeshDownloadRequest = 0x0017,
        ExportRequest = 0x0018,
        Status = 0x0030,
        PreviewFrame = 0x0031,
        Event = 0x0032,
        ScanResult = 0x0033,
        CompareResult = 0x0034,
        CadUploadResult = 0x0035,
        BulkBegin = 0x0040,
        BulkChunk = 0x0041,
        BulkEnd = 0x0042,
        BulkCancel = 0x0043,
    };

    enum class NackReason : std::uint16_t
    {
        Incompatible = 0x0001,
        Unsupported = 0x0002,
        Unauthorized = 0x0003,
        LeaseRequired = 0x0004,
        LeaseHeld = 0x0005,
        InvalidPayload = 0x0006,
        InvalidState = 0x0007,
        Busy = 0x0008,
        ResourceLimit = 0x0009,
        TransferCrcMismatch = 0x000A,
        NotFound = 0x000B,
    };

    enum class TrustClass : std::uint8_t
    {
        Usb = 1,
        Lan = 2,
    };

    enum class ClientRole : std::uint8_t
    {
        Observer = 1,
        Controller = 2,
    };

    enum class BulkKind : std::uint16_t
    {
        CadUpload = 1,
        MeshDownload = 2,
        ExportDownload = 3,
    };

    enum class MeshAttribute : std::uint32_t
    {
        Positions = 1U,
        Indices = 2U,
        Deviation = 4U,
    };

    enum class ExportFormat : std::uint32_t
    {
        Stl = 1U,
        Obj = 2U,
        Ply = 3U,
    };

    struct FrameHeader final
    {
        std::array<std::byte, 4> magic{};
        std::uint16_t versionMajor{};
        std::uint16_t versionMinor{};
        MessageType msgType{};
        std::uint16_t flags{};
        std::uint32_t payloadLen{};
        std::uint32_t seq{};
        std::uint32_t crc32c{};
    };

    enum class DecodeError : std::uint8_t
    {
        None,
        NeedMore,
        BufferTooSmall,
        InvalidMagic,
        IncompatibleVersion,
        InvalidFlags,
        ResourceLimit,
        CrcMismatch,
        UnknownType,
        InvalidPayload,
    };

    [[nodiscard]] constexpr std::uint32_t perTypeMaxPayload(const MessageType type) noexcept
    {
        switch (type) {
            case MessageType::Hello:
            case MessageType::HelloAck:
            case MessageType::AuthResponse:
            case MessageType::Nack:
            case MessageType::StartScan:
            case MessageType::ScanResult:
            case MessageType::CadUploadResult:
                return 64U;
            case MessageType::PairingRequest:
                return 96U;
            case MessageType::PairingResult:
            case MessageType::RunCompare:
            case MessageType::MeshDownloadRequest:
            case MessageType::ExportRequest:
                return 32U;
            case MessageType::AuthResult:
            case MessageType::ShutdownNotice:
            case MessageType::SubscribePreview:
                return 16U;
            case MessageType::Ping:
            case MessageType::Pong:
            case MessageType::AcquireControl:
            case MessageType::ReleaseControl:
            case MessageType::AbortScan:
            case MessageType::HomeAll:
            case MessageType::SetLed:
                return 8U;
            case MessageType::CadUploadBegin:
            case MessageType::Status:
            case MessageType::Event:
            case MessageType::BulkBegin:
                return 128U;
            case MessageType::PreviewFrame:
            case MessageType::BulkChunk:
                return MAX_BULK_CHUNK_BYTES;
            case MessageType::CompareResult:
                return 96U;
            case MessageType::BulkEnd:
            case MessageType::BulkCancel:
                return 16U;
        }
        return MAX_CONTROL_PAYLOAD_BYTES;
    }

    [[nodiscard]] constexpr std::uint32_t maxPayloadBytes(const MessageType type) noexcept
    {
        return perTypeMaxPayload(type);
    }

    [[nodiscard]] constexpr bool isKnownMessageType(const MessageType type) noexcept
    {
        switch (type) {
            case MessageType::Hello:
            case MessageType::HelloAck:
            case MessageType::PairingRequest:
            case MessageType::PairingResult:
            case MessageType::AuthResponse:
            case MessageType::AuthResult:
            case MessageType::Ping:
            case MessageType::Pong:
            case MessageType::AcquireControl:
            case MessageType::ReleaseControl:
            case MessageType::Nack:
            case MessageType::ShutdownNotice:
            case MessageType::StartScan:
            case MessageType::AbortScan:
            case MessageType::HomeAll:
            case MessageType::SetLed:
            case MessageType::RunCompare:
            case MessageType::SubscribePreview:
            case MessageType::CadUploadBegin:
            case MessageType::MeshDownloadRequest:
            case MessageType::ExportRequest:
            case MessageType::Status:
            case MessageType::PreviewFrame:
            case MessageType::Event:
            case MessageType::ScanResult:
            case MessageType::CompareResult:
            case MessageType::CadUploadResult:
            case MessageType::BulkBegin:
            case MessageType::BulkChunk:
            case MessageType::BulkEnd:
            case MessageType::BulkCancel:
                return true;
        }
        return false;
    }

    static_assert(API_VERSION_MAJOR == 1U && API_VERSION_MINOR == 0U);
    static_assert(DEFAULT_TCP_PORT == 47800U);
    static_assert(HEADER_SIZE == 24U);
    static_assert(MAX_CONTROL_PAYLOAD_BYTES == 65'536U);
    static_assert(MAX_BULK_CHUNK_BYTES == 262'144U);
    static_assert(MAX_MESH_VERTICES == 2'000'000U);
    static_assert(MAX_MESH_TRIANGLES == 4'000'000U);
} // namespace svx::api::client
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,performance-enum-size)

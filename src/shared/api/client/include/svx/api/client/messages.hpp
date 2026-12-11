#pragma once

#include "svx/api/client/auth.hpp"
#include "svx/api/client/wire.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,bugprone-macro-parentheses,readability-simplify-boolean-expr)
// Codec offsets, sizes, enum ranges, and reserved fields mirror the normative v1.0 tables.
namespace svx::api::client
{
    struct Hello final
    {
        static constexpr MessageType TYPE{ MessageType::Hello };
        static constexpr std::size_t WIRE_SIZE{ 40U };
        std::uint32_t capabilities{};
        std::array<char, 32> clientName{};
    };
    struct HelloAck final
    {
        static constexpr MessageType TYPE{ MessageType::HelloAck };
        static constexpr std::size_t WIRE_SIZE{ 32U };
        bool authRequired{};
        TrustClass trustClass{};
        std::uint64_t sessionId{};
        AuthNonce authNonce{};
        std::uint32_t keepaliveTimeoutMs{ SESSION_TIMEOUT_MS };
    };
    struct Nack final
    {
        static constexpr MessageType TYPE{ MessageType::Nack };
        static constexpr std::size_t WIRE_SIZE{ 12U };
        NackReason reason{};
        std::uint16_t rejectedMsgType{};
        std::uint32_t requestSeq{};
        std::uint32_t detail{};
    };
    struct Ping final
    {
        static constexpr MessageType TYPE{ MessageType::Ping };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint64_t senderMonotonicMs{};
    };
    struct Pong final
    {
        static constexpr MessageType TYPE{ MessageType::Pong };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint64_t senderMonotonicMs{};
    };
    struct PairingRequest final
    {
        static constexpr MessageType TYPE{ MessageType::PairingRequest };
        static constexpr std::size_t WIRE_SIZE{ 36U };
        std::uint32_t displayCodeId{};
        std::array<char, 32> clientLabel{};
    };
    struct PairingResult final
    {
        static constexpr MessageType TYPE{ MessageType::PairingResult };
        static constexpr std::size_t WIRE_SIZE{ 24U };
        std::uint32_t displayCodeId{};
        bool approved{};
        PairingSecret pairingSecret{};
    };
    struct AuthResponse final
    {
        static constexpr MessageType TYPE{ MessageType::AuthResponse };
        static constexpr std::size_t WIRE_SIZE{ 48U };
        AuthNonce clientNonce{};
        Sha256Digest hmacSha256{};
    };
    struct AuthResult final
    {
        static constexpr MessageType TYPE{ MessageType::AuthResult };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        bool authenticated{};
        ClientRole role{ ClientRole::Observer };
        std::uint32_t sessionTimeoutMs{ SESSION_TIMEOUT_MS };
    };
    struct AcquireControl final
    {
        static constexpr MessageType TYPE{ MessageType::AcquireControl };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint32_t requestedLeaseMs{};
    };
    struct ReleaseControl final
    {
        static constexpr MessageType TYPE{ MessageType::ReleaseControl };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint32_t leaseId{};
    };
    struct ShutdownNotice final
    {
        static constexpr MessageType TYPE{ MessageType::ShutdownNotice };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint32_t reason{};
        std::uint32_t graceMs{};
        std::uint64_t deadlineMonotonicMs{};
    };
    struct StartScan final
    {
        static constexpr MessageType TYPE{ MessageType::StartScan };
        static constexpr std::size_t WIRE_SIZE{ 32U };
        std::uint64_t scanId{};
        std::uint16_t scanMode{};
        std::uint16_t requestedViews{};
        std::uint16_t settleMs{};
        std::int32_t turntableStartMdeg{};
        std::int32_t turntableEndMdeg{};
        std::int32_t tiltStartMdeg{};
        std::int32_t tiltEndMdeg{};
    };
    struct CancelScan final
    {
        static constexpr MessageType TYPE{ MessageType::AbortScan };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint64_t scanId{};
    };
    using AbortScan = CancelScan;
    struct HomeAll final
    {
        static constexpr MessageType TYPE{ MessageType::HomeAll };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint32_t timeoutMs{};
    };
    struct SetLed final
    {
        static constexpr MessageType TYPE{ MessageType::SetLed };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint32_t pwmPermille{};
    };
    struct StartCompare final
    {
        static constexpr MessageType TYPE{ MessageType::RunCompare };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint64_t meshId{};
        std::uint64_t cadId{};
    };
    using RunCompare = StartCompare;
    struct SubscribePreview final
    {
        static constexpr MessageType TYPE{ MessageType::SubscribePreview };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        bool enabled{};
        std::uint32_t maxFps{};
        std::uint32_t jpegQuality{};
    };
    struct CadUploadBegin final
    {
        static constexpr MessageType TYPE{ MessageType::CadUploadBegin };
        static constexpr std::size_t WIRE_SIZE{ 32U };
        std::uint32_t transferId{};
        std::uint64_t totalBytes{};
        std::uint32_t sourceCrc32c{};
        std::uint32_t fileExtension{ 1U };
    };
    struct MeshDownloadRequest final
    {
        static constexpr MessageType TYPE{ MessageType::MeshDownloadRequest };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint64_t meshId{};
        std::uint32_t requestedAttributes{};
    };
    struct ExportRequest final
    {
        static constexpr MessageType TYPE{ MessageType::ExportRequest };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint64_t objectId{};
        ExportFormat exportFormat{};
        bool withDeviation{};
    };
    struct StatusUpdate final
    {
        static constexpr MessageType TYPE{ MessageType::Status };
        static constexpr std::size_t WIRE_SIZE{ 64U };
        std::uint32_t state{};
        std::uint32_t faultFlags{};
        std::uint64_t scanId{};
        std::int32_t turntableMdeg{};
        std::int32_t tiltMdeg{};
        std::uint32_t completedViews{};
        std::uint32_t totalViews{};
        std::uint32_t progressPermille{};
        std::array<char, 12> currentOperation{};
        std::uint64_t uptimeMs{};
        std::uint32_t leaseOwner{};
    };
    using Status = StatusUpdate;
    struct PreviewFrame final
    {
        static constexpr MessageType TYPE{ MessageType::PreviewFrame };
        static constexpr std::size_t WIRE_SIZE{ 8U };
        std::uint32_t frameId{};
        std::span<const std::byte> jpegBytes{};
    };
    struct Event final
    {
        static constexpr MessageType TYPE{ MessageType::Event };
        static constexpr std::size_t WIRE_SIZE{ 64U };
        std::uint32_t eventCode{};
        std::uint32_t severity{};
        std::uint64_t relatedObjectId{};
        std::uint64_t timestampMs{};
        std::int64_t detail{};
        std::array<char, 32> text{};
    };
    struct ScanResult final
    {
        static constexpr MessageType TYPE{ MessageType::ScanResult };
        static constexpr std::size_t WIRE_SIZE{ 32U };
        std::uint64_t scanId{};
        std::uint64_t meshId{};
        std::uint32_t outcome{};
        std::uint32_t vertexCount{};
        std::uint32_t triangleCount{};
    };
    struct CompareResult final
    {
        static constexpr MessageType TYPE{ MessageType::CompareResult };
        static constexpr std::size_t WIRE_SIZE{ 48U };
        std::uint64_t meshId{};
        std::uint64_t cadId{};
        float minMm{};
        float maxMm{};
        float meanMm{};
        float rmsMm{};
        float standardDeviationMm{};
        std::uint32_t correspondences{};
    };
    struct CadUploadResult final
    {
        static constexpr MessageType TYPE{ MessageType::CadUploadResult };
        static constexpr std::size_t WIRE_SIZE{ 24U };
        std::uint32_t transferId{};
        std::uint32_t outcome{};
        std::uint64_t cadId{};
        std::uint32_t bytesAccepted{};
    };
    struct BulkBegin final
    {
        static constexpr MessageType TYPE{ MessageType::BulkBegin };
        static constexpr std::size_t WIRE_SIZE{ 24U };
        std::uint32_t transferId{};
        BulkKind bulkKind{};
        std::uint64_t totalBytes{};
        std::span<const std::byte> metadata{};
    };
    struct BulkChunk final
    {
        static constexpr MessageType TYPE{ MessageType::BulkChunk };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint32_t transferId{};
        std::uint64_t offset{};
        std::span<const std::byte> data{};
    };
    struct BulkEnd final
    {
        static constexpr MessageType TYPE{ MessageType::BulkEnd };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint32_t transferId{};
        std::uint64_t totalBytes{};
        std::uint32_t totalCrc32c{};
    };
    struct BulkCancel final
    {
        static constexpr MessageType TYPE{ MessageType::BulkCancel };
        static constexpr std::size_t WIRE_SIZE{ 16U };
        std::uint32_t transferId{};
        std::uint32_t reason{};
        std::uint64_t bytesAccepted{};
    };
    struct MeshDescriptor final
    {
        static constexpr std::size_t WIRE_SIZE{ 48U };
        std::uint64_t meshId{};
        std::uint32_t vertexCount{};
        std::uint32_t triangleCount{};
        std::uint32_t attributeMask{};
        std::array<float, 3> bboxMinMm{};
        std::array<float, 3> bboxMaxMm{};
    };

    static_assert(Hello::WIRE_SIZE == 40U && HelloAck::WIRE_SIZE == 32U);
    static_assert(PairingRequest::WIRE_SIZE == 36U && PairingResult::WIRE_SIZE == 24U);
    static_assert(AuthResponse::WIRE_SIZE == 48U && AuthResult::WIRE_SIZE == 8U);
    static_assert(Nack::WIRE_SIZE == 12U && Ping::WIRE_SIZE == 8U && Pong::WIRE_SIZE == 8U);
    static_assert(BulkBegin::WIRE_SIZE == 24U && BulkChunk::WIRE_SIZE == 16U);
    static_assert(BulkEnd::WIRE_SIZE == 16U && BulkCancel::WIRE_SIZE == 16U);
    static_assert(MeshDescriptor::WIRE_SIZE == 48U);
    static_assert(StartScan::WIRE_SIZE == 32U && CancelScan::WIRE_SIZE == 8U);
    static_assert(HomeAll::WIRE_SIZE == 8U && SetLed::WIRE_SIZE == 8U);
    static_assert(StartCompare::WIRE_SIZE == 16U && SubscribePreview::WIRE_SIZE == 16U);
    static_assert(CadUploadBegin::WIRE_SIZE == 32U && MeshDownloadRequest::WIRE_SIZE == 16U);
    static_assert(ExportRequest::WIRE_SIZE == 16U && StatusUpdate::WIRE_SIZE == 64U);
    static_assert(Event::WIRE_SIZE == 64U && ScanResult::WIRE_SIZE == 32U);
    static_assert(CompareResult::WIRE_SIZE == 48U && CadUploadResult::WIRE_SIZE == 24U);
    static_assert(ShutdownNotice::WIRE_SIZE == 16U && AcquireControl::WIRE_SIZE == 8U);
    static_assert(ReleaseControl::WIRE_SIZE == 8U && PreviewFrame::WIRE_SIZE == 8U);

    namespace detail
    {
        template<typename ByteAt>
        [[nodiscard]] inline bool decodeUtf8Character(const std::size_t size,
                                                      const std::size_t index,
                                                      const ByteAt byteAt,
                                                      std::uint32_t& codePoint,
                                                      std::size_t& length) noexcept
        {
            const auto first{ byteAt(index) };
            if (first >= 0x20U && first <= 0x7EU) {
                codePoint = first;
                length = 1U;
                return true;
            }
            if (first >= 0xC2U && first <= 0xDFU) {
                codePoint = first & 0x1FU;
                length = 2U;
            }
            else if (first >= 0xE0U && first <= 0xEFU) {
                codePoint = first & 0x0FU;
                length = 3U;
            }
            else if (first >= 0xF0U && first <= 0xF4U) {
                codePoint = first & 0x07U;
                length = 4U;
            }
            else {
                return false;
            }
            if (length > size - index) {
                return false;
            }
            for (std::size_t continuation{ 1U }; continuation < length; ++continuation) {
                const auto next{ byteAt(index + continuation) };
                if ((next & 0xC0U) != 0x80U) {
                    return false;
                }
                codePoint = (codePoint << 6U) | (next & 0x3FU);
            }
            return (length != 2U || codePoint >= 0x80U) &&
                   (length != 3U || (codePoint >= 0x800U && (codePoint < 0xD800U || codePoint > 0xDFFFU))) &&
                   (length != 4U || (codePoint >= 0x10000U && codePoint <= 0x10FFFFU));
        }

        template<typename ByteAt>
        [[nodiscard]] inline bool validText(const std::size_t size,
                                            const bool requireVisible,
                                            const ByteAt byteAt) noexcept
        {
            bool visible{};
            bool nulSeen{};
            for (std::size_t i{}; i < size;) {
                const auto byte{ byteAt(i) };
                if (byte == 0U) {
                    nulSeen = true;
                    ++i;
                    continue;
                }
                if (nulSeen) {
                    return false;
                }

                std::uint32_t codePoint{};
                std::size_t length{};
                if (!decodeUtf8Character(size, i, byteAt, codePoint, length) ||
                    (codePoint >= 0x7FU && codePoint <= 0x9FU)) {
                    return false;
                }
                visible = visible || codePoint > 0x20U;
                i += length;
            }
            return !requireVisible || visible;
        }

        template<typename ByteAt>
        [[nodiscard]] inline bool validAsciiText(const std::size_t size, const ByteAt byteAt) noexcept
        {
            bool nulSeen{};
            for (std::size_t i{}; i < size; ++i) {
                const auto byte{ byteAt(i) };
                if (byte == 0U) {
                    nulSeen = true;
                }
                else if (nulSeen || byte < 0x20U || byte > 0x7EU) {
                    return false;
                }
            }
            return true;
        }

        template<std::size_t N>
        [[nodiscard]] inline bool decodeText(const std::span<const std::byte> input,
                                             std::array<char, N>& output,
                                             const bool requireVisible) noexcept
        {
            if (input.size() < N || !validText(N, requireVisible, [&input](const std::size_t index) {
                return std::to_integer<unsigned char>(input[index]);
            })) {
                return false;
            }
            for (std::size_t i{}; i < N; ++i) {
                output[i] = static_cast<char>(std::to_integer<unsigned char>(input[i]));
            }
            return true;
        }

        template<std::size_t N>
        [[nodiscard]] inline bool encodeText(const std::array<char, N>& input,
                                             std::span<std::byte> output) noexcept
        {
            if (output.size() < N || !validText(N, false, [&input](const std::size_t index) {
                return static_cast<unsigned char>(input[index]);
            })) {
                return false;
            }
            for (std::size_t i{}; i < N; ++i) {
                const auto byte{ static_cast<unsigned char>(input[i]) };
                output[i] = std::byte{ byte };
            }
            return true;
        }

        template<std::size_t N>
        [[nodiscard]] inline bool decodeAsciiText(const std::span<const std::byte> input,
                                                  std::array<char, N>& output) noexcept
        {
            if (input.size() < N || !validAsciiText(N, [&input](const std::size_t index) {
                return std::to_integer<unsigned char>(input[index]);
            })) {
                return false;
            }
            for (std::size_t i{}; i < N; ++i) {
                output[i] = static_cast<char>(std::to_integer<unsigned char>(input[i]));
            }
            return true;
        }

        template<std::size_t N>
        [[nodiscard]] inline bool encodeAsciiText(const std::array<char, N>& input,
                                                  const std::span<std::byte> output) noexcept
        {
            if (output.size() < N || !validAsciiText(N, [&input](const std::size_t index) {
                return static_cast<unsigned char>(input[index]);
            })) {
                return false;
            }
            for (std::size_t i{}; i < N; ++i) {
                output[i] = std::byte{ static_cast<unsigned char>(input[i]) };
            }
            return true;
        }

        [[nodiscard]] inline bool zero(std::uint8_t value) noexcept { return value == 0U; }

        [[nodiscard]] inline bool isExactPositiveZero(const float value) noexcept
        {
            return std::bit_cast<std::uint32_t>(value) == 0U;
        }
    } // namespace detail

#define SVX_ENCODE_BEGIN(type)                                                                               \
    [[nodiscard]] inline bool encodePayload(const type& message, const std::span<std::byte> out) noexcept    \
    {                                                                                                        \
        if (out.size() < type::WIRE_SIZE) {                                                                  \
            return false;                                                                                    \
        }                                                                                                    \
        ByteWriter writer{ out };

#define SVX_ENCODE_END(...)                                                                                  \
    return __VA_ARGS__;                                                                                      \
    }

#define SVX_DECODE_BEGIN(type)                                                                               \
    [[nodiscard]] inline bool decodePayload(const std::span<const std::byte> in, type& message) noexcept     \
    {                                                                                                        \
        if (in.size() < type::WIRE_SIZE) {                                                                   \
            return false;                                                                                    \
        }                                                                                                    \
        ByteReader reader{ in };

#define SVX_DECODE_END(...)                                                                                  \
    return __VA_ARGS__;                                                                                      \
    }

    SVX_ENCODE_BEGIN(Hello)
    if (!detail::validText(message.clientName.size(), true, [&message](const std::size_t index) {
        return static_cast<unsigned char>(message.clientName[index]);
    })) {
        return false;
    }
    SVX_ENCODE_END(writer.u32(message.capabilities) && writer.u32(0U) &&
                   detail::encodeText(message.clientName, out.subspan(writer.position(), 32U)) &&
                   (writer.position() + 32U <= out.size()))

    SVX_DECODE_BEGIN(Hello)
    std::uint32_t reserved{};
    SVX_DECODE_END(reader.u32(message.capabilities) && reader.u32(reserved) && reserved == 0U &&
                   detail::decodeText(in.subspan(8U, 32U), message.clientName, true))

    SVX_ENCODE_BEGIN(HelloAck)
    bool nonceZero{ true };
    for (const auto byte : message.authNonce) {
        nonceZero = nonceZero && byte == std::byte{};
    }
    if (message.keepaliveTimeoutMs != SESSION_TIMEOUT_MS ||
        (message.trustClass == TrustClass::Usb && (message.authRequired || !nonceZero)) ||
        (message.trustClass == TrustClass::Lan && !message.authRequired) ||
        (message.trustClass != TrustClass::Usb && message.trustClass != TrustClass::Lan)) {
        return false;
    }
    SVX_ENCODE_END(writer.u8(message.authRequired ? 1U : 0U) &&
                   writer.u8(static_cast<std::uint8_t>(message.trustClass)) && writer.u16(0U) &&
                   writer.u64(message.sessionId) && writer.bytes(message.authNonce) &&
                   writer.u32(message.keepaliveTimeoutMs))

    SVX_DECODE_BEGIN(HelloAck)
    std::uint8_t authRequired{};
    std::uint8_t trust{};
    std::uint16_t reserved{};
    if (!(reader.u8(authRequired) && reader.u8(trust) && reader.u16(reserved) &&
          reader.u64(message.sessionId) && reader.bytes(message.authNonce) &&
          reader.u32(message.keepaliveTimeoutMs))) {
        return false;
    }
    SVX_DECODE_END(authRequired <= 1U && reserved == 0U &&
                   (trust == static_cast<std::uint8_t>(TrustClass::Usb) ||
                    trust == static_cast<std::uint8_t>(TrustClass::Lan)) &&
                   message.keepaliveTimeoutMs == SESSION_TIMEOUT_MS &&
                   (trust == static_cast<std::uint8_t>(TrustClass::Usb) ? authRequired == 0U
                                                                        : authRequired == 1U) &&
                   (trust != static_cast<std::uint8_t>(TrustClass::Usb) ||
                    [&message] {
                        bool nonceZero{ true };
                        for (const auto byte : message.authNonce) {
                            nonceZero = nonceZero && byte == std::byte{};
                        }
                        return nonceZero;
                    }()) &&
                   ((message.authRequired = (authRequired != 0U)),
                    (message.trustClass = static_cast<TrustClass>(trust)),
                    true))

    SVX_ENCODE_BEGIN(PairingRequest)
    SVX_ENCODE_END(writer.u32(message.displayCodeId) &&
                   detail::encodeText(message.clientLabel, out.subspan(writer.position(), 32U)) &&
                   (writer.position() + 32U <= out.size()))
    SVX_DECODE_BEGIN(PairingRequest)
    SVX_DECODE_END(reader.u32(message.displayCodeId) &&
                   detail::decodeText(in.subspan(4U, 32U), message.clientLabel, false))

    SVX_ENCODE_BEGIN(PairingResult)
    if (!message.approved) {
        for (const auto byte : message.pairingSecret) {
            if (byte != std::byte{}) {
                return false;
            }
        }
    }
    SVX_ENCODE_END(writer.u32(message.displayCodeId) && writer.u8(message.approved ? 1U : 0U) &&
                   writer.zeroes(3U) && writer.bytes(message.pairingSecret))
    SVX_DECODE_BEGIN(PairingResult)
    std::uint8_t approved{};
    std::uint8_t reserved0{};
    std::uint8_t reserved1{};
    std::uint8_t reserved2{};
    if (!(reader.u32(message.displayCodeId) && reader.u8(approved) && reader.u8(reserved0) &&
          reader.u8(reserved1) && reader.u8(reserved2) && reader.bytes(message.pairingSecret))) {
        return false;
    }
    bool secretZero{ true };
    for (const auto byte : message.pairingSecret) {
        secretZero = secretZero && byte == std::byte{};
    }
    SVX_DECODE_END(approved <= 1U && reserved0 == 0U && reserved1 == 0U && reserved2 == 0U &&
                   ((message.approved = approved != 0U), true) && (message.approved || secretZero))

    SVX_ENCODE_BEGIN(AuthResponse)
    SVX_ENCODE_END(writer.bytes(message.clientNonce) && writer.bytes(message.hmacSha256))
    SVX_DECODE_BEGIN(AuthResponse)
    SVX_DECODE_END(reader.bytes(message.clientNonce) && reader.bytes(message.hmacSha256))

    SVX_ENCODE_BEGIN(AuthResult)
    if ((message.role != ClientRole::Observer && message.role != ClientRole::Controller) ||
        message.sessionTimeoutMs == 0U) {
        return false;
    }
    SVX_ENCODE_END(writer.u8(message.authenticated ? 1U : 0U) &&
                   writer.u8(static_cast<std::uint8_t>(message.role)) && writer.u16(0U) &&
                   writer.u32(message.sessionTimeoutMs))
    SVX_DECODE_BEGIN(AuthResult)
    std::uint8_t authenticated{};
    std::uint8_t role{};
    std::uint16_t reserved{};
    if (!(reader.u8(authenticated) && reader.u8(role) && reader.u16(reserved) &&
          reader.u32(message.sessionTimeoutMs))) {
        return false;
    }
    SVX_DECODE_END(authenticated <= 1U && reserved == 0U &&
                   (role == static_cast<std::uint8_t>(ClientRole::Observer) ||
                    role == static_cast<std::uint8_t>(ClientRole::Controller)) &&
                   message.sessionTimeoutMs > 0U &&
                   ((message.authenticated = authenticated != 0U),
                    (message.role = static_cast<ClientRole>(role)),
                    true))

    SVX_ENCODE_BEGIN(Ping)
    SVX_ENCODE_END(writer.u64(message.senderMonotonicMs))
    SVX_DECODE_BEGIN(Ping)
    SVX_DECODE_END(reader.u64(message.senderMonotonicMs))
    SVX_ENCODE_BEGIN(Pong)
    SVX_ENCODE_END(writer.u64(message.senderMonotonicMs))
    SVX_DECODE_BEGIN(Pong)
    SVX_DECODE_END(reader.u64(message.senderMonotonicMs))

    SVX_ENCODE_BEGIN(AcquireControl)
    if (message.requestedLeaseMs == 0U || message.requestedLeaseMs > SESSION_TIMEOUT_MS) {
        return false;
    }
    SVX_ENCODE_END(writer.u32(message.requestedLeaseMs) && writer.u32(0U))
    SVX_DECODE_BEGIN(AcquireControl)
    std::uint32_t flags{};
    SVX_DECODE_END(reader.u32(message.requestedLeaseMs) && reader.u32(flags) && flags == 0U &&
                   message.requestedLeaseMs >= 1U && message.requestedLeaseMs <= SESSION_TIMEOUT_MS)
    SVX_ENCODE_BEGIN(ReleaseControl)
    SVX_ENCODE_END(writer.u32(message.leaseId) && writer.u32(0U))
    SVX_DECODE_BEGIN(ReleaseControl)
    std::uint32_t reason{};
    SVX_DECODE_END(reader.u32(message.leaseId) && reader.u32(reason) && reason == 0U)

    SVX_ENCODE_BEGIN(Nack)
    if (static_cast<std::uint16_t>(message.reason) < 1U ||
        static_cast<std::uint16_t>(message.reason) > static_cast<std::uint16_t>(NackReason::NotFound)) {
        return false;
    }
    SVX_ENCODE_END(writer.u16(static_cast<std::uint16_t>(message.reason)) &&
                   writer.u16(message.rejectedMsgType) && writer.u32(message.requestSeq) &&
                   writer.u32(message.detail))
    SVX_DECODE_BEGIN(Nack)
    std::uint16_t reason{};
    SVX_DECODE_END(reader.u16(reason) && reader.u16(message.rejectedMsgType) &&
                   reader.u32(message.requestSeq) && reader.u32(message.detail) && reason >= 1U &&
                   reason <= static_cast<std::uint16_t>(NackReason::NotFound) &&
                   ((message.reason = static_cast<NackReason>(reason)), true))

    SVX_ENCODE_BEGIN(ShutdownNotice)
    SVX_ENCODE_END(writer.u32(message.reason) && writer.u32(message.graceMs) &&
                   writer.u64(message.deadlineMonotonicMs))
    SVX_DECODE_BEGIN(ShutdownNotice)
    SVX_DECODE_END(reader.u32(message.reason) && reader.u32(message.graceMs) &&
                   reader.u64(message.deadlineMonotonicMs))

    SVX_ENCODE_BEGIN(StartScan)
    if (message.scanMode < 1U || message.scanMode > 2U || message.requestedViews < 1U ||
        message.requestedViews > 720U || message.settleMs > 10'000U ||
        message.turntableStartMdeg < -360'000 || message.turntableStartMdeg > 720'000 ||
        message.turntableEndMdeg < -360'000 || message.turntableEndMdeg > 720'000 ||
        message.tiltStartMdeg < -45'000 || message.tiltStartMdeg > 90'000 || message.tiltEndMdeg < -45'000 ||
        message.tiltEndMdeg > 90'000) {
        return false;
    }
    SVX_ENCODE_END(writer.u64(message.scanId) && writer.u16(message.scanMode) &&
                   writer.u16(message.requestedViews) && writer.u16(message.settleMs) && writer.u16(0U) &&
                   writer.u32(static_cast<std::uint32_t>(message.turntableStartMdeg)) &&
                   writer.u32(static_cast<std::uint32_t>(message.turntableEndMdeg)) &&
                   writer.u32(static_cast<std::uint32_t>(message.tiltStartMdeg)) &&
                   writer.u32(static_cast<std::uint32_t>(message.tiltEndMdeg)))
    SVX_DECODE_BEGIN(StartScan)
    std::uint16_t flags{};
    std::uint32_t turntableStart{};
    std::uint32_t turntableEnd{};
    std::uint32_t tiltStart{};
    std::uint32_t tiltEnd{};
    if (!(reader.u64(message.scanId) && reader.u16(message.scanMode) && reader.u16(message.requestedViews) &&
          reader.u16(message.settleMs) && reader.u16(flags) && reader.u32(turntableStart) &&
          reader.u32(turntableEnd) && reader.u32(tiltStart) && reader.u32(tiltEnd))) {
        return false;
    }
    message.turntableStartMdeg = static_cast<std::int32_t>(std::bit_cast<std::int32_t>(turntableStart));
    message.turntableEndMdeg = static_cast<std::int32_t>(std::bit_cast<std::int32_t>(turntableEnd));
    message.tiltStartMdeg = static_cast<std::int32_t>(std::bit_cast<std::int32_t>(tiltStart));
    message.tiltEndMdeg = static_cast<std::int32_t>(std::bit_cast<std::int32_t>(tiltEnd));
    SVX_DECODE_END(flags == 0U && message.scanMode >= 1U && message.scanMode <= 2U &&
                   message.requestedViews >= 1U && message.requestedViews <= 720U &&
                   message.settleMs <= 10'000U && message.turntableStartMdeg >= -360'000 &&
                   message.turntableStartMdeg <= 720'000 && message.turntableEndMdeg >= -360'000 &&
                   message.turntableEndMdeg <= 720'000 && message.tiltStartMdeg >= -45'000 &&
                   message.tiltStartMdeg <= 90'000 && message.tiltEndMdeg >= -45'000 &&
                   message.tiltEndMdeg <= 90'000)

    SVX_ENCODE_BEGIN(CancelScan)
    SVX_ENCODE_END(writer.u64(message.scanId))
    SVX_DECODE_BEGIN(CancelScan)
    SVX_DECODE_END(reader.u64(message.scanId))
    SVX_ENCODE_BEGIN(HomeAll)
    SVX_ENCODE_END(writer.u32(message.timeoutMs) && writer.u32(0U))
    SVX_DECODE_BEGIN(HomeAll)
    std::uint32_t flags{};
    SVX_DECODE_END(reader.u32(message.timeoutMs) && reader.u32(flags) && flags == 0U)
    SVX_ENCODE_BEGIN(SetLed)
    if (message.pwmPermille > 1000U) {
        return false;
    }
    SVX_ENCODE_END(writer.u32(message.pwmPermille) && writer.u32(0U))
    SVX_DECODE_BEGIN(SetLed)
    std::uint32_t flags{};
    SVX_DECODE_END(reader.u32(message.pwmPermille) && reader.u32(flags) && flags == 0U &&
                   message.pwmPermille <= 1000U)
    SVX_ENCODE_BEGIN(StartCompare)
    SVX_ENCODE_END(writer.u64(message.meshId) && writer.u64(message.cadId))
    SVX_DECODE_BEGIN(StartCompare)
    SVX_DECODE_END(reader.u64(message.meshId) && reader.u64(message.cadId))
    SVX_ENCODE_BEGIN(SubscribePreview)
    if (message.maxFps < 1U || message.maxFps > 5U || message.jpegQuality < 1U ||
        message.jpegQuality > 100U) {
        return false;
    }
    SVX_ENCODE_END(writer.u32(message.enabled ? 1U : 0U) && writer.u32(message.maxFps) &&
                   writer.u32(message.jpegQuality) && writer.u32(0U))
    SVX_DECODE_BEGIN(SubscribePreview)
    std::uint32_t enabled{};
    std::uint32_t flags{};
    SVX_DECODE_END(reader.u32(enabled) && reader.u32(message.maxFps) && reader.u32(message.jpegQuality) &&
                   reader.u32(flags) && enabled <= 1U && flags == 0U && message.maxFps >= 1U &&
                   message.maxFps <= 5U && message.jpegQuality >= 1U && message.jpegQuality <= 100U &&
                   ((message.enabled = enabled != 0U), true))

    SVX_ENCODE_BEGIN(CadUploadBegin)
    if (message.totalBytes > MAX_CAD_UPLOAD_BYTES || message.fileExtension != 1U ||
        message.transferId == 0U) {
        return false;
    }
    SVX_ENCODE_END(writer.u32(message.transferId) && writer.u32(0U) && writer.u64(message.totalBytes) &&
                   writer.u32(message.sourceCrc32c) && writer.u32(message.fileExtension) && writer.u64(0U))
    SVX_DECODE_BEGIN(CadUploadBegin)
    std::uint32_t flags{};
    std::uint64_t reserved{};
    SVX_DECODE_END(reader.u32(message.transferId) && reader.u32(flags) && reader.u64(message.totalBytes) &&
                   reader.u32(message.sourceCrc32c) && reader.u32(message.fileExtension) &&
                   reader.u64(reserved) && message.transferId != 0U && flags == 0U &&
                   message.totalBytes <= MAX_CAD_UPLOAD_BYTES && message.fileExtension == 1U &&
                   reserved == 0U)
    SVX_ENCODE_BEGIN(MeshDownloadRequest)
    if ((message.requestedAttributes & ~7U) != 0U || (message.requestedAttributes & 3U) != 3U) {
        return false;
    }
    SVX_ENCODE_END(writer.u64(message.meshId) && writer.u32(message.requestedAttributes) && writer.u32(0U))
    SVX_DECODE_BEGIN(MeshDownloadRequest)
    std::uint32_t flags{};
    SVX_DECODE_END(reader.u64(message.meshId) && reader.u32(message.requestedAttributes) &&
                   reader.u32(flags) && flags == 0U && (message.requestedAttributes & ~7U) == 0U &&
                   (message.requestedAttributes & 3U) == 3U)
    SVX_ENCODE_BEGIN(ExportRequest)
    if (static_cast<std::uint32_t>(message.exportFormat) < static_cast<std::uint32_t>(ExportFormat::Stl) ||
        static_cast<std::uint32_t>(message.exportFormat) > static_cast<std::uint32_t>(ExportFormat::Ply)) {
        return false;
    }
    SVX_ENCODE_END(writer.u64(message.objectId) &&
                   writer.u32(static_cast<std::uint32_t>(message.exportFormat)) &&
                   writer.u8(message.withDeviation ? 1U : 0U) && writer.zeroes(3U))
    SVX_DECODE_BEGIN(ExportRequest)
    std::uint32_t format{};
    std::uint8_t withDeviation{};
    std::uint8_t reserved0{};
    std::uint8_t reserved1{};
    std::uint8_t reserved2{};
    SVX_DECODE_END(reader.u64(message.objectId) && reader.u32(format) && reader.u8(withDeviation) &&
                   reader.u8(reserved0) && reader.u8(reserved1) && reader.u8(reserved2) && format >= 1U &&
                   format <= 3U && withDeviation <= 1U && reserved0 == 0U && reserved1 == 0U &&
                   reserved2 == 0U &&
                   ((message.exportFormat = static_cast<ExportFormat>(format)),
                    (message.withDeviation = withDeviation != 0U),
                    true))

    [[nodiscard]] inline bool encodePayload(const StatusUpdate& message,
                                            const std::span<std::byte> out) noexcept
    {
        if (out.size() < StatusUpdate::WIRE_SIZE) {
            return false;
        }
        ByteWriter writer{ out };
        if (message.progressPermille > 1000U) {
            return false;
        }
        if (!(writer.u32(message.state) && writer.u32(message.faultFlags) && writer.u64(message.scanId) &&
              writer.u32(static_cast<std::uint32_t>(message.turntableMdeg)) &&
              writer.u32(static_cast<std::uint32_t>(message.tiltMdeg)) &&
              writer.u32(message.completedViews) && writer.u32(message.totalViews) &&
              writer.u32(message.progressPermille) &&
              detail::encodeAsciiText(message.currentOperation, out.subspan(36U, 12U)))) {
            return false;
        }
        writeU64LE(out.subspan(48U, 8U), message.uptimeMs);
        writeU32LE(out.subspan(56U, 4U), message.leaseOwner);
        writeU32LE(out.subspan(60U, 4U), 0U);
        return true;
    }
    SVX_DECODE_BEGIN(StatusUpdate)
    std::uint32_t reserved{};
    std::uint32_t turntableMdeg{};
    std::uint32_t tiltMdeg{};
    SVX_DECODE_END(reader.u32(message.state) && reader.u32(message.faultFlags) &&
                   reader.u64(message.scanId) && reader.u32(turntableMdeg) && reader.u32(tiltMdeg) &&
                   reader.u32(message.completedViews) && reader.u32(message.totalViews) &&
                   reader.u32(message.progressPermille) &&
                   detail::decodeAsciiText(in.subspan(36U, 12U), message.currentOperation) &&
                   ((message.turntableMdeg = std::bit_cast<std::int32_t>(turntableMdeg)),
                    (message.tiltMdeg = std::bit_cast<std::int32_t>(tiltMdeg)),
                    true) &&
                   ((message.uptimeMs = readU64LE(in.subspan(48U, 8U))),
                    (message.leaseOwner = readU32LE(in.subspan(56U, 4U))),
                    (reserved = readU32LE(in.subspan(60U, 4U))),
                    true) &&
                   reserved == 0U && message.progressPermille <= 1000U)

    [[nodiscard]] inline bool encodePayload(const PreviewFrame& message,
                                            const std::span<std::byte> out) noexcept
    {
        if (message.jpegBytes.size() > MAX_BULK_CHUNK_BYTES - 8U ||
            out.size() < 8U + message.jpegBytes.size()) {
            return false;
        }
        ByteWriter writer{ out };
        return writer.u32(message.frameId) &&
               writer.u32(static_cast<std::uint32_t>(message.jpegBytes.size())) &&
               writer.bytes(message.jpegBytes);
    }
    [[nodiscard]] inline bool decodePayload(const std::span<const std::byte> in,
                                            PreviewFrame& message) noexcept
    {
        if (in.size() < 8U) {
            return false;
        }
        ByteReader reader{ in };
        std::uint32_t jpegSize{};
        return reader.u32(message.frameId) && reader.u32(jpegSize) && jpegSize == in.size() - 8U &&
               ((message.jpegBytes = in.subspan(8U)), true);
    }

    SVX_ENCODE_BEGIN(Event)
    SVX_ENCODE_END(writer.u32(message.eventCode) && writer.u32(message.severity) &&
                   writer.u64(message.relatedObjectId) && writer.u64(message.timestampMs) &&
                   writer.u64(static_cast<std::uint64_t>(message.detail)) &&
                   detail::encodeAsciiText(message.text, out.subspan(writer.position(), 32U)))
    SVX_DECODE_BEGIN(Event)
    std::uint64_t detail{};
    if (!(reader.u32(message.eventCode) && reader.u32(message.severity) &&
          reader.u64(message.relatedObjectId) && reader.u64(message.timestampMs) && reader.u64(detail) &&
          detail::decodeAsciiText(in.subspan(32U, 32U), message.text))) {
        return false;
    }
    SVX_DECODE_END(((message.detail = static_cast<std::int64_t>(std::bit_cast<std::int64_t>(detail))), true))

    SVX_ENCODE_BEGIN(ScanResult)
    SVX_ENCODE_END(writer.u64(message.scanId) && writer.u64(message.meshId) && writer.u32(message.outcome) &&
                   writer.u32(message.vertexCount) && writer.u32(message.triangleCount) && writer.u32(0U))
    SVX_DECODE_BEGIN(ScanResult)
    std::uint32_t reserved{};
    SVX_DECODE_END(reader.u64(message.scanId) && reader.u64(message.meshId) && reader.u32(message.outcome) &&
                   reader.u32(message.vertexCount) && reader.u32(message.triangleCount) &&
                   reader.u32(reserved) && reserved == 0U)

    SVX_ENCODE_BEGIN(CompareResult)
    SVX_ENCODE_END(writer.u64(message.meshId) && writer.u64(message.cadId) && writer.f32(message.minMm) &&
                   writer.f32(message.maxMm) && writer.f32(message.meanMm) && writer.f32(message.rmsMm) &&
                   writer.f32(message.standardDeviationMm) && writer.u32(message.correspondences) &&
                   writer.u64(0U))
    SVX_DECODE_BEGIN(CompareResult)
    std::uint64_t reserved{};
    SVX_DECODE_END(reader.u64(message.meshId) && reader.u64(message.cadId) && reader.f32(message.minMm) &&
                   reader.f32(message.maxMm) && reader.f32(message.meanMm) && reader.f32(message.rmsMm) &&
                   reader.f32(message.standardDeviationMm) && reader.u32(message.correspondences) &&
                   reader.u64(reserved) && reserved == 0U)

    SVX_ENCODE_BEGIN(CadUploadResult)
    if (message.outcome < 1U || message.outcome > 3U) {
        return false;
    }
    SVX_ENCODE_END(writer.u32(message.transferId) && writer.u32(message.outcome) &&
                   writer.u64(message.cadId) && writer.u32(message.bytesAccepted) && writer.u32(0U))
    SVX_DECODE_BEGIN(CadUploadResult)
    std::uint32_t reserved{};
    SVX_DECODE_END(reader.u32(message.transferId) && reader.u32(message.outcome) &&
                   reader.u64(message.cadId) && reader.u32(message.bytesAccepted) && reader.u32(reserved) &&
                   reserved == 0U && message.outcome >= 1U && message.outcome <= 3U)

    [[nodiscard]] inline bool encodePayload(const BulkBegin& message, const std::span<std::byte> out) noexcept
    {
        if (message.transferId == 0U ||
            message.metadata.size() + 24U > perTypeMaxPayload(MessageType::BulkBegin) ||
            out.size() < 24U + message.metadata.size()) {
            return false;
        }
        const bool validTotal{
            (message.bulkKind == BulkKind::CadUpload && message.totalBytes <= MAX_CAD_UPLOAD_BYTES) ||
            (message.bulkKind == BulkKind::MeshDownload && message.totalBytes <= MAX_MESH_DOWNLOAD_BYTES) ||
            (message.bulkKind == BulkKind::ExportDownload && message.totalBytes <= MAX_EXPORT_DOWNLOAD_BYTES)
        };
        if (!validTotal) {
            return false;
        }
        ByteWriter writer{ out };
        return writer.u32(message.transferId) && writer.u16(static_cast<std::uint16_t>(message.bulkKind)) &&
               writer.u16(0U) && writer.u64(message.totalBytes) &&
               writer.u32(static_cast<std::uint32_t>(message.metadata.size())) && writer.u32(0U) &&
               writer.bytes(message.metadata);
    }
    [[nodiscard]] inline bool decodePayload(const std::span<const std::byte> in, BulkBegin& message) noexcept
    {
        if (in.size() < 24U) {
            return false;
        }
        ByteReader reader{ in };
        std::uint16_t kind{};
        std::uint16_t flags{};
        std::uint32_t metadataLength{};
        std::uint32_t reserved{};
        if (!(reader.u32(message.transferId) && reader.u16(kind) && reader.u16(flags) &&
              reader.u64(message.totalBytes) && reader.u32(metadataLength) && reader.u32(reserved) &&
              flags == 0U && reserved == 0U && metadataLength == in.size() - 24U &&
              message.transferId != 0U && kind >= 1U && kind <= 3U)) {
            return false;
        }
        message.bulkKind = static_cast<BulkKind>(kind);
        message.metadata = in.subspan(24U);
        return (message.bulkKind == BulkKind::CadUpload && message.totalBytes <= MAX_CAD_UPLOAD_BYTES) ||
               (message.bulkKind == BulkKind::MeshDownload &&
                message.totalBytes <= MAX_MESH_DOWNLOAD_BYTES) ||
               (message.bulkKind == BulkKind::ExportDownload &&
                message.totalBytes <= MAX_EXPORT_DOWNLOAD_BYTES);
    }

    [[nodiscard]] inline bool encodePayload(const BulkChunk& message, const std::span<std::byte> out) noexcept
    {
        if (message.data.size() + 16U > MAX_BULK_CHUNK_BYTES || out.size() < 16U + message.data.size() ||
            message.transferId == 0U) {
            return false;
        }
        ByteWriter writer{ out };
        return writer.u32(message.transferId) && writer.u64(message.offset) &&
               writer.u32(static_cast<std::uint32_t>(message.data.size())) && writer.bytes(message.data);
    }
    [[nodiscard]] inline bool decodePayload(const std::span<const std::byte> in, BulkChunk& message) noexcept
    {
        if (in.size() < 16U) {
            return false;
        }
        ByteReader reader{ in };
        std::uint32_t chunkBytes{};
        return reader.u32(message.transferId) && reader.u64(message.offset) && reader.u32(chunkBytes) &&
               message.transferId != 0U && chunkBytes == in.size() - 16U &&
               ((message.data = in.subspan(16U)), true);
    }

    SVX_ENCODE_BEGIN(BulkEnd)
    SVX_ENCODE_END(message.transferId != 0U && writer.u32(message.transferId) &&
                   writer.u64(message.totalBytes) && writer.u32(message.totalCrc32c))
    SVX_DECODE_BEGIN(BulkEnd)
    SVX_DECODE_END(reader.u32(message.transferId) && reader.u64(message.totalBytes) &&
                   reader.u32(message.totalCrc32c) && message.transferId != 0U)
    SVX_ENCODE_BEGIN(BulkCancel)
    SVX_ENCODE_END(writer.u32(message.transferId) && writer.u32(message.reason) &&
                   writer.u64(message.bytesAccepted))
    SVX_DECODE_BEGIN(BulkCancel)
    SVX_DECODE_END(reader.u32(message.transferId) && reader.u32(message.reason) &&
                   reader.u64(message.bytesAccepted) && message.transferId != 0U)

    SVX_ENCODE_BEGIN(MeshDescriptor)
    if (message.vertexCount > MAX_MESH_VERTICES || message.triangleCount > MAX_MESH_TRIANGLES ||
        (message.attributeMask & 3U) != 3U || (message.attributeMask & ~7U) != 0U) {
        return false;
    }
    for (std::size_t i{}; i < 3U; ++i) {
        if (!std::isfinite(message.bboxMinMm[i]) || !std::isfinite(message.bboxMaxMm[i]) ||
            message.bboxMaxMm[i] < message.bboxMinMm[i]) {
            return false;
        }
    }
    if (message.vertexCount == 0U &&
        (message.triangleCount != 0U || !detail::isExactPositiveZero(message.bboxMinMm[0]) ||
         !detail::isExactPositiveZero(message.bboxMinMm[1]) ||
         !detail::isExactPositiveZero(message.bboxMinMm[2]) ||
         !detail::isExactPositiveZero(message.bboxMaxMm[0]) ||
         !detail::isExactPositiveZero(message.bboxMaxMm[1]) ||
         !detail::isExactPositiveZero(message.bboxMaxMm[2]))) {
        return false;
    }
    SVX_ENCODE_END(writer.u64(message.meshId) && writer.u32(message.vertexCount) &&
                   writer.u32(message.triangleCount) && writer.u32(message.attributeMask) && writer.u32(0U) &&
                   writer.f32(message.bboxMinMm[0]) && writer.f32(message.bboxMinMm[1]) &&
                   writer.f32(message.bboxMinMm[2]) && writer.f32(message.bboxMaxMm[0]) &&
                   writer.f32(message.bboxMaxMm[1]) && writer.f32(message.bboxMaxMm[2]))
    SVX_DECODE_BEGIN(MeshDescriptor)
    std::uint32_t reserved{};
    SVX_DECODE_END(reader.u64(message.meshId) && reader.u32(message.vertexCount) &&
                   reader.u32(message.triangleCount) && reader.u32(message.attributeMask) &&
                   reader.u32(reserved) && reader.f32(message.bboxMinMm[0]) &&
                   reader.f32(message.bboxMinMm[1]) && reader.f32(message.bboxMinMm[2]) &&
                   reader.f32(message.bboxMaxMm[0]) && reader.f32(message.bboxMaxMm[1]) &&
                   reader.f32(message.bboxMaxMm[2]) && reserved == 0U &&
                   message.vertexCount <= MAX_MESH_VERTICES && message.triangleCount <= MAX_MESH_TRIANGLES &&
                   (message.attributeMask & 3U) == 3U && (message.attributeMask & ~7U) == 0U &&
                   std::isfinite(message.bboxMinMm[0]) && std::isfinite(message.bboxMinMm[1]) &&
                   std::isfinite(message.bboxMinMm[2]) && std::isfinite(message.bboxMaxMm[0]) &&
                   std::isfinite(message.bboxMaxMm[1]) && std::isfinite(message.bboxMaxMm[2]) &&
                   message.bboxMaxMm[0] >= message.bboxMinMm[0] &&
                   message.bboxMaxMm[1] >= message.bboxMinMm[1] &&
                   message.bboxMaxMm[2] >= message.bboxMinMm[2] &&
                   (message.vertexCount != 0U ||
                    (message.triangleCount == 0U && detail::isExactPositiveZero(message.bboxMinMm[0]) &&
                     detail::isExactPositiveZero(message.bboxMinMm[1]) &&
                     detail::isExactPositiveZero(message.bboxMinMm[2]) &&
                     detail::isExactPositiveZero(message.bboxMaxMm[0]) &&
                     detail::isExactPositiveZero(message.bboxMaxMm[1]) &&
                     detail::isExactPositiveZero(message.bboxMaxMm[2]))))

#undef SVX_ENCODE_BEGIN
#undef SVX_ENCODE_END
#undef SVX_DECODE_BEGIN
#undef SVX_DECODE_END
} // namespace svx::api::client
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,bugprone-macro-parentheses,readability-simplify-boolean-expr)

#include <gtest/gtest.h>

#include "svx/api/client/client_api.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

namespace
{
    // Allocation counting is deliberately active only in the narrow codec/reader scopes below.
    std::atomic<bool> gAllocGuardActive{};
    std::atomic<std::size_t> gAllocCount{};

    class ScopedAllocGuard final
    {
      public:
        ScopedAllocGuard() noexcept
        {
            gAllocCount.store(0U, std::memory_order_relaxed);
            gAllocGuardActive.store(true, std::memory_order_relaxed);
        }
        ~ScopedAllocGuard() { gAllocGuardActive.store(false, std::memory_order_relaxed); }

        [[nodiscard]] static std::size_t count() noexcept
        {
            gAllocGuardActive.store(false, std::memory_order_relaxed);
            return gAllocCount.load(std::memory_order_relaxed);
        }
    };

    class Prng final
    {
      public:
        explicit constexpr Prng(std::uint64_t seed) noexcept
          : m_stateValue{ seed }
        {
        }
        [[nodiscard]] constexpr std::uint32_t next() noexcept
        {
            m_stateValue ^= m_stateValue << 13U;
            m_stateValue ^= m_stateValue >> 7U;
            m_stateValue ^= m_stateValue << 17U;
            return static_cast<std::uint32_t>(m_stateValue);
        }

      private:
        std::uint64_t m_stateValue{};
    };

    [[nodiscard]] bool spanBytesEqual(const std::span<const std::byte> left,
                                      const std::span<const std::byte> right) noexcept
    {
        return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
    }

    [[nodiscard]] bool equalFieldwise(const svx::api::client::Hello& left,
                                      const svx::api::client::Hello& right) noexcept
    {
        return left.capabilities == right.capabilities && left.clientName == right.clientName;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::HelloAck& left,
                                      const svx::api::client::HelloAck& right) noexcept
    {
        return left.authRequired == right.authRequired && left.trustClass == right.trustClass &&
               left.sessionId == right.sessionId && left.authNonce == right.authNonce &&
               left.keepaliveTimeoutMs == right.keepaliveTimeoutMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::PairingRequest& left,
                                      const svx::api::client::PairingRequest& right) noexcept
    {
        return left.displayCodeId == right.displayCodeId && left.clientLabel == right.clientLabel;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::PairingResult& left,
                                      const svx::api::client::PairingResult& right) noexcept
    {
        return left.displayCodeId == right.displayCodeId && left.approved == right.approved &&
               left.pairingSecret == right.pairingSecret;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::AuthResponse& left,
                                      const svx::api::client::AuthResponse& right) noexcept
    {
        return left.clientNonce == right.clientNonce && left.hmacSha256 == right.hmacSha256;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::AuthResult& left,
                                      const svx::api::client::AuthResult& right) noexcept
    {
        return left.authenticated == right.authenticated && left.role == right.role &&
               left.sessionTimeoutMs == right.sessionTimeoutMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::Ping& left,
                                      const svx::api::client::Ping& right) noexcept
    {
        return left.senderMonotonicMs == right.senderMonotonicMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::Pong& left,
                                      const svx::api::client::Pong& right) noexcept
    {
        return left.senderMonotonicMs == right.senderMonotonicMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::AcquireControl& left,
                                      const svx::api::client::AcquireControl& right) noexcept
    {
        return left.requestedLeaseMs == right.requestedLeaseMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::ReleaseControl& left,
                                      const svx::api::client::ReleaseControl& right) noexcept
    {
        return left.leaseId == right.leaseId;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::Nack& left,
                                      const svx::api::client::Nack& right) noexcept
    {
        return left.reason == right.reason && left.rejectedMsgType == right.rejectedMsgType &&
               left.requestSeq == right.requestSeq && left.detail == right.detail;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::ShutdownNotice& left,
                                      const svx::api::client::ShutdownNotice& right) noexcept
    {
        return left.reason == right.reason && left.graceMs == right.graceMs &&
               left.deadlineMonotonicMs == right.deadlineMonotonicMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::StartScan& left,
                                      const svx::api::client::StartScan& right) noexcept
    {
        return left.scanId == right.scanId && left.scanMode == right.scanMode &&
               left.requestedViews == right.requestedViews && left.settleMs == right.settleMs &&
               left.turntableStartMdeg == right.turntableStartMdeg &&
               left.turntableEndMdeg == right.turntableEndMdeg && left.tiltStartMdeg == right.tiltStartMdeg &&
               left.tiltEndMdeg == right.tiltEndMdeg;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::AbortScan& left,
                                      const svx::api::client::AbortScan& right) noexcept
    {
        return left.scanId == right.scanId;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::HomeAll& left,
                                      const svx::api::client::HomeAll& right) noexcept
    {
        return left.timeoutMs == right.timeoutMs;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::SetLed& left,
                                      const svx::api::client::SetLed& right) noexcept
    {
        return left.pwmPermille == right.pwmPermille;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::RunCompare& left,
                                      const svx::api::client::RunCompare& right) noexcept
    {
        return left.meshId == right.meshId && left.cadId == right.cadId;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::SubscribePreview& left,
                                      const svx::api::client::SubscribePreview& right) noexcept
    {
        return left.enabled == right.enabled && left.maxFps == right.maxFps &&
               left.jpegQuality == right.jpegQuality;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::CadUploadBegin& left,
                                      const svx::api::client::CadUploadBegin& right) noexcept
    {
        return left.transferId == right.transferId && left.totalBytes == right.totalBytes &&
               left.sourceCrc32c == right.sourceCrc32c && left.fileExtension == right.fileExtension;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::MeshDownloadRequest& left,
                                      const svx::api::client::MeshDownloadRequest& right) noexcept
    {
        return left.meshId == right.meshId && left.requestedAttributes == right.requestedAttributes;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::ExportRequest& left,
                                      const svx::api::client::ExportRequest& right) noexcept
    {
        return left.objectId == right.objectId && left.exportFormat == right.exportFormat &&
               left.withDeviation == right.withDeviation;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::Status& left,
                                      const svx::api::client::Status& right) noexcept
    {
        return left.state == right.state && left.faultFlags == right.faultFlags &&
               left.scanId == right.scanId && left.turntableMdeg == right.turntableMdeg &&
               left.tiltMdeg == right.tiltMdeg && left.completedViews == right.completedViews &&
               left.totalViews == right.totalViews && left.progressPermille == right.progressPermille &&
               left.currentOperation == right.currentOperation && left.uptimeMs == right.uptimeMs &&
               left.leaseOwner == right.leaseOwner;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::PreviewFrame& left,
                                      const svx::api::client::PreviewFrame& right) noexcept
    {
        return left.frameId == right.frameId && spanBytesEqual(left.jpegBytes, right.jpegBytes);
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::Event& left,
                                      const svx::api::client::Event& right) noexcept
    {
        return left.eventCode == right.eventCode && left.severity == right.severity &&
               left.relatedObjectId == right.relatedObjectId && left.timestampMs == right.timestampMs &&
               left.detail == right.detail && left.text == right.text;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::ScanResult& left,
                                      const svx::api::client::ScanResult& right) noexcept
    {
        return left.scanId == right.scanId && left.meshId == right.meshId && left.outcome == right.outcome &&
               left.vertexCount == right.vertexCount && left.triangleCount == right.triangleCount;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::CompareResult& left,
                                      const svx::api::client::CompareResult& right) noexcept
    {
        return left.meshId == right.meshId && left.cadId == right.cadId && left.minMm == right.minMm &&
               left.maxMm == right.maxMm && left.meanMm == right.meanMm && left.rmsMm == right.rmsMm &&
               left.standardDeviationMm == right.standardDeviationMm &&
               left.correspondences == right.correspondences;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::CadUploadResult& left,
                                      const svx::api::client::CadUploadResult& right) noexcept
    {
        return left.transferId == right.transferId && left.outcome == right.outcome &&
               left.cadId == right.cadId && left.bytesAccepted == right.bytesAccepted;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::BulkBegin& left,
                                      const svx::api::client::BulkBegin& right) noexcept
    {
        return left.transferId == right.transferId && left.bulkKind == right.bulkKind &&
               left.totalBytes == right.totalBytes && spanBytesEqual(left.metadata, right.metadata);
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::BulkChunk& left,
                                      const svx::api::client::BulkChunk& right) noexcept
    {
        return left.transferId == right.transferId && left.offset == right.offset &&
               spanBytesEqual(left.data, right.data);
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::BulkEnd& left,
                                      const svx::api::client::BulkEnd& right) noexcept
    {
        return left.transferId == right.transferId && left.totalBytes == right.totalBytes &&
               left.totalCrc32c == right.totalCrc32c;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::BulkCancel& left,
                                      const svx::api::client::BulkCancel& right) noexcept
    {
        return left.transferId == right.transferId && left.reason == right.reason &&
               left.bytesAccepted == right.bytesAccepted;
    }
    [[nodiscard]] bool equalFieldwise(const svx::api::client::MeshDescriptor& left,
                                      const svx::api::client::MeshDescriptor& right) noexcept
    {
        return left.meshId == right.meshId && left.vertexCount == right.vertexCount &&
               left.triangleCount == right.triangleCount && left.attributeMask == right.attributeMask &&
               left.bboxMinMm == right.bboxMinMm && left.bboxMaxMm == right.bboxMaxMm;
    }

    template<typename Message>
    [[nodiscard]] bool roundTrip(const Message& input)
    {
        std::array<std::byte, 262'144U> frame{};
        const auto encoded{ svx::api::client::encodeFrame(input, 0x12345678U, frame) };
        if (encoded.error != svx::api::client::EncodeError::None) {
            return false;
        }
        Message decoded{};
        if (!svx::api::client::decodePayload(
              std::span<const std::byte>{ frame }.subspan(svx::api::client::HEADER_SIZE, Message::WIRE_SIZE),
              decoded)) {
            return false;
        }
        return equalFieldwise(input, decoded);
    }

    static_assert(svx::api::client::FrameHeader{}.magic.size() == 4U);
    static_assert(svx::api::client::WIRE_HEADER_SIZE == 24U);
    static_assert(svx::api::client::Hello::WIRE_SIZE == 40U);
    static_assert(svx::api::client::HelloAck::WIRE_SIZE == 32U);
    static_assert(svx::api::client::PairingRequest::WIRE_SIZE == 36U);
    static_assert(svx::api::client::PairingResult::WIRE_SIZE == 24U);
    static_assert(svx::api::client::AuthResponse::WIRE_SIZE == 48U);
    static_assert(svx::api::client::AuthResult::WIRE_SIZE == 8U);
    static_assert(svx::api::client::Ping::WIRE_SIZE == 8U);
    static_assert(svx::api::client::Pong::WIRE_SIZE == 8U);
    static_assert(svx::api::client::AcquireControl::WIRE_SIZE == 8U);
    static_assert(svx::api::client::ReleaseControl::WIRE_SIZE == 8U);
    static_assert(svx::api::client::Nack::WIRE_SIZE == 12U);
    static_assert(svx::api::client::ShutdownNotice::WIRE_SIZE == 16U);
    static_assert(svx::api::client::StartScan::WIRE_SIZE == 32U);
    static_assert(svx::api::client::AbortScan::WIRE_SIZE == 8U);
    static_assert(svx::api::client::HomeAll::WIRE_SIZE == 8U);
    static_assert(svx::api::client::SetLed::WIRE_SIZE == 8U);
    static_assert(svx::api::client::RunCompare::WIRE_SIZE == 16U);
    static_assert(svx::api::client::SubscribePreview::WIRE_SIZE == 16U);
    static_assert(svx::api::client::CadUploadBegin::WIRE_SIZE == 32U);
    static_assert(svx::api::client::MeshDownloadRequest::WIRE_SIZE == 16U);
    static_assert(svx::api::client::ExportRequest::WIRE_SIZE == 16U);
    static_assert(svx::api::client::Status::WIRE_SIZE == 64U);
    static_assert(svx::api::client::PreviewFrame::WIRE_SIZE == 8U);
    static_assert(svx::api::client::Event::WIRE_SIZE == 64U);
    static_assert(svx::api::client::ScanResult::WIRE_SIZE == 32U);
    static_assert(svx::api::client::CompareResult::WIRE_SIZE == 48U);
    static_assert(svx::api::client::CadUploadResult::WIRE_SIZE == 24U);
    static_assert(svx::api::client::BulkBegin::WIRE_SIZE == 24U);
    static_assert(svx::api::client::BulkChunk::WIRE_SIZE == 16U);
    static_assert(svx::api::client::BulkEnd::WIRE_SIZE == 16U);
    static_assert(svx::api::client::BulkCancel::WIRE_SIZE == 16U);
    static_assert(svx::api::client::MeshDescriptor::WIRE_SIZE == 48U);
} // namespace

void* operator new(std::size_t size) // NOLINT(cppcoreguidelines-no-malloc) -- allocator hook must count
                                     // malloc-backed allocations
{
    if (gAllocGuardActive.load(std::memory_order_relaxed)) {
        gAllocCount.fetch_add(1U, std::memory_order_relaxed);
    }
    if (void* pointer{ std::malloc(size) }) { // NOLINT(cppcoreguidelines-no-malloc) -- global allocator hook
        return pointer;
    }
    throw std::bad_alloc{};
}

void* operator new[](
  std::size_t size) // NOLINT(cppcoreguidelines-no-malloc) -- array allocation delegates to the hook above
{
    return ::operator new(size);
}
void* operator new(std::size_t size,
                   const std::nothrow_t&
                     nothrow) noexcept // NOLINT(cppcoreguidelines-no-malloc) -- global nothrow allocator hook
{
    (void)nothrow;
    try {
        return ::operator new(size);
    } catch (...) {
        return nullptr;
    }
}
void* operator new[](
  std::size_t size,
  const std::nothrow_t& nothrow) noexcept // NOLINT(cppcoreguidelines-no-malloc) -- global nothrow array hook
{
    (void)nothrow;
    return ::operator new(size, std::nothrow);
}
void operator delete(
  void* pointer) noexcept // NOLINT(cppcoreguidelines-no-malloc) -- paired with malloc-backed global new
{
    std::free(pointer); // NOLINT(cppcoreguidelines-no-malloc) -- global delete hook
}
void operator delete[](
  void* pointer) noexcept // NOLINT(cppcoreguidelines-no-malloc) -- paired with malloc-backed global new
{
    std::free(pointer); // NOLINT(cppcoreguidelines-no-malloc) -- global delete[] hook
}
void operator delete(
  void* pointer,
  std::size_t size) noexcept // NOLINT(cppcoreguidelines-no-malloc) -- paired with sized global delete
{
    (void)size;
    std::free(pointer); // NOLINT(cppcoreguidelines-no-malloc) -- sized delete hook
}
void operator delete[](
  void* pointer,
  std::size_t size) noexcept // NOLINT(cppcoreguidelines-no-malloc) -- paired with sized array delete
{
    (void)size;
    std::free(pointer); // NOLINT(cppcoreguidelines-no-malloc) -- sized delete[] hook
}

TEST(ClientApiCrc32c, VectorsChunkingAndIndependentCrossCheck)
{
    namespace api = svx::api::client;
    constexpr std::string_view check{ "123456789" };
    EXPECT_EQ(0xE3069283U, api::crc32cText(check));
    EXPECT_EQ(0U, api::crc32c({}));

    const auto checkBytes{ [&] {
        std::array<std::byte, 9> bytes{};
        for (std::size_t i{}; i < bytes.size(); ++i) {
            bytes[i] = std::byte{ static_cast<unsigned char>(check[i]) };
        }
        return bytes;
    }() };

    Prng prng{ 0xC0DEC0DEC0DEC0DEULL };
    for (std::size_t length{}; length < 4096U; ++length) {
        std::array<std::byte, 4096U> bytes{};
        for (std::size_t i{}; i < length; ++i) {
            bytes[i] = std::byte{ static_cast<unsigned char>(prng.next()) };
        }
        std::uint32_t independent{ 0xFFFFFFFFU };
        for (std::size_t i{}; i < length; ++i) {
            independent ^= std::to_integer<std::uint32_t>(bytes[i]);
            for (unsigned bit{}; bit < 8U; ++bit) {
                independent = (independent >> 1U) ^ ((independent & 1U) != 0U ? 0x82F63B78U : 0U);
            }
        }
        independent ^= 0xFFFFFFFFU;
        EXPECT_EQ(independent, api::crc32c(std::span<const std::byte>{ bytes }.first(length)));
    }

    api::Crc32c streaming{};
    streaming.update(std::span<const std::byte>{ checkBytes }.first(3U));
    streaming.update(std::span<const std::byte>{ checkBytes }.subspan(3U, 2U));
    streaming.update(std::span<const std::byte>{ checkBytes }.subspan(5U));
    EXPECT_EQ(api::crc32c(checkBytes), streaming.finalize());
}

TEST(ClientApiAuth, Sha256HmacAndConstantTimeVectors)
{
    namespace api = svx::api::client;
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable SHA-256 test vector
    constexpr std::array<std::byte, 3> abc{ std::byte{ 'a' }, std::byte{ 'b' }, std::byte{ 'c' } };
    const auto abcDigest{ api::sha256(abc) };
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable SHA-256 golden vector
    const std::array<std::byte, 32> abcExpected{
        std::byte{ 0xBA }, std::byte{ 0x78 }, std::byte{ 0x16 }, std::byte{ 0xBF }, std::byte{ 0x8F },
        std::byte{ 0x01 }, std::byte{ 0xCF }, std::byte{ 0xEA }, std::byte{ 0x41 }, std::byte{ 0x41 },
        std::byte{ 0x40 }, std::byte{ 0xDE }, std::byte{ 0x5D }, std::byte{ 0xAE }, std::byte{ 0x22 },
        std::byte{ 0x23 }, std::byte{ 0xB0 }, std::byte{ 0x03 }, std::byte{ 0x61 }, std::byte{ 0xA3 },
        std::byte{ 0x96 }, std::byte{ 0x17 }, std::byte{ 0x7A }, std::byte{ 0x9C }, std::byte{ 0xB4 },
        std::byte{ 0x10 }, std::byte{ 0xFF }, std::byte{ 0x61 }, std::byte{ 0xF2 }, std::byte{ 0x00 },
        std::byte{ 0x15 }, std::byte{ 0xAD }
    };
    EXPECT_EQ(abcExpected, abcDigest);
    const auto emptySha{ api::sha256(std::span<const std::byte>{}) };
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable SHA-256 golden vector
    const std::array<std::byte, 32> emptyShaExpected{
        std::byte{ 0xe3 }, std::byte{ 0xb0 }, std::byte{ 0xc4 }, std::byte{ 0x42 }, std::byte{ 0x98 },
        std::byte{ 0xfc }, std::byte{ 0x1c }, std::byte{ 0x14 }, std::byte{ 0x9a }, std::byte{ 0xfb },
        std::byte{ 0xf4 }, std::byte{ 0xc8 }, std::byte{ 0x99 }, std::byte{ 0x6f }, std::byte{ 0xb9 },
        std::byte{ 0x24 }, std::byte{ 0x27 }, std::byte{ 0xae }, std::byte{ 0x41 }, std::byte{ 0xe4 },
        std::byte{ 0x64 }, std::byte{ 0x9b }, std::byte{ 0x93 }, std::byte{ 0x4c }, std::byte{ 0xa4 },
        std::byte{ 0x95 }, std::byte{ 0x99 }, std::byte{ 0x1b }, std::byte{ 0x78 }, std::byte{ 0x52 },
        std::byte{ 0xb8 }, std::byte{ 0x55 }
    };
    EXPECT_TRUE(api::constantTimeEqual(emptySha, emptyShaExpected));

    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable HMAC test vector
    const std::array<std::byte, 4> key1{
        std::byte{ 'J' }, std::byte{ 'e' }, std::byte{ 'f' }, std::byte{ 'e' }
    };
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable HMAC test vector
    const std::array<std::byte, 28> data1{
        std::byte{ 'w' }, std::byte{ 'h' }, std::byte{ 'a' }, std::byte{ 't' }, std::byte{ ' ' },
        std::byte{ 'd' }, std::byte{ 'o' }, std::byte{ ' ' }, std::byte{ 'y' }, std::byte{ 'a' },
        std::byte{ ' ' }, std::byte{ 'w' }, std::byte{ 'a' }, std::byte{ 'n' }, std::byte{ 't' },
        std::byte{ ' ' }, std::byte{ 'f' }, std::byte{ 'o' }, std::byte{ 'r' }, std::byte{ ' ' },
        std::byte{ 'n' }, std::byte{ 'o' }, std::byte{ 't' }, std::byte{ 'h' }, std::byte{ 'i' },
        std::byte{ 'n' }, std::byte{ 'g' }, std::byte{ '?' }
    };
    const auto h1{ api::hmacSha256(key1, data1) };
    const api::Sha256Digest h1Expected{
        std::byte{ 0x5B }, std::byte{ 0xDC }, std::byte{ 0xC1 }, std::byte{ 0x46 }, std::byte{ 0xBF },
        std::byte{ 0x60 }, std::byte{ 0x75 }, std::byte{ 0x4E }, std::byte{ 0x6A }, std::byte{ 0x04 },
        std::byte{ 0x24 }, std::byte{ 0x26 }, std::byte{ 0x08 }, std::byte{ 0x95 }, std::byte{ 0x75 },
        std::byte{ 0xC7 }, std::byte{ 0x5A }, std::byte{ 0x00 }, std::byte{ 0x3F }, std::byte{ 0x08 },
        std::byte{ 0x9D }, std::byte{ 0x27 }, std::byte{ 0x39 }, std::byte{ 0x83 }, std::byte{ 0x9D },
        std::byte{ 0xEC }, std::byte{ 0x58 }, std::byte{ 0xB9 }, std::byte{ 0x64 }, std::byte{ 0xEC },
        std::byte{ 0x38 }, std::byte{ 0x43 }
    };
    EXPECT_TRUE(api::constantTimeEqual(h1, h1Expected));

    std::array<std::byte, 20> key2{};
    key2.fill(std::byte{ 0x0B });
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable HMAC test vector
    const std::array<std::byte, 8> data2{ std::byte{ 'H' }, std::byte{ 'i' }, std::byte{ ' ' },
                                          std::byte{ 'T' }, std::byte{ 'h' }, std::byte{ 'e' },
                                          std::byte{ 'r' }, std::byte{ 'e' } };
    const api::Sha256Digest h2Expected{
        std::byte{ 0xB0 }, std::byte{ 0x34 }, std::byte{ 0x4C }, std::byte{ 0x61 }, std::byte{ 0xD8 },
        std::byte{ 0xDB }, std::byte{ 0x38 }, std::byte{ 0x53 }, std::byte{ 0x5C }, std::byte{ 0xA8 },
        std::byte{ 0xAF }, std::byte{ 0xCE }, std::byte{ 0xAF }, std::byte{ 0x0B }, std::byte{ 0xF1 },
        std::byte{ 0x2B }, std::byte{ 0x88 }, std::byte{ 0x1D }, std::byte{ 0xC2 }, std::byte{ 0x00 },
        std::byte{ 0xC9 }, std::byte{ 0x83 }, std::byte{ 0x3D }, std::byte{ 0xA7 }, std::byte{ 0x26 },
        std::byte{ 0xE9 }, std::byte{ 0x37 }, std::byte{ 0x6C }, std::byte{ 0x2E }, std::byte{ 0x32 },
        std::byte{ 0xCF }, std::byte{ 0xF7 }
    };
    const auto h2{ api::hmacSha256(key2, data2) };
    EXPECT_TRUE(api::constantTimeEqual(h2, h2Expected));
    EXPECT_FALSE(api::constantTimeEqual(h1, std::span<const std::byte>{ h1Expected }.first(31U)));
    auto modified{ h1Expected };
    modified[31] ^= std::byte{ 1U };
    EXPECT_FALSE(api::constantTimeEqual(h1, modified));

    api::PairingSecret authSecret{};
    api::AuthNonce serverNonce{};
    api::AuthNonce clientNonce{};
    for (std::size_t i{}; i < authSecret.size(); ++i) {
        authSecret[i] = std::byte{ static_cast<unsigned char>(i) };
    }
    for (std::size_t i{}; i < serverNonce.size(); ++i) {
        serverNonce[i] = std::byte{ static_cast<unsigned char>(0x10U + i) };
        clientNonce[i] = std::byte{ static_cast<unsigned char>(0x20U + i) };
    }
    constexpr std::uint16_t clientMajor{ 0x1234U };
    constexpr std::uint16_t clientMinor{ 0x5678U };
    constexpr std::uint16_t serverMajor{ 1U };
    constexpr std::uint16_t serverMinor{ 2U };
    // Independently generated by Python hmac.new() with:
    // "SVXD-AUTH-v1" || serverNonce || clientNonce || LE(clientMajor, clientMinor,
    // serverMajor, serverMinor).
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- exact cryptographic contract vector
    const api::Sha256Digest authExpected{
        std::byte{ 0xEB }, std::byte{ 0x34 }, std::byte{ 0x30 }, std::byte{ 0xB3 }, std::byte{ 0x90 },
        std::byte{ 0x52 }, std::byte{ 0x54 }, std::byte{ 0xDD }, std::byte{ 0xDF }, std::byte{ 0x20 },
        std::byte{ 0xFE }, std::byte{ 0xE8 }, std::byte{ 0x38 }, std::byte{ 0x0C }, std::byte{ 0xCD },
        std::byte{ 0x6A }, std::byte{ 0xA4 }, std::byte{ 0xA3 }, std::byte{ 0xD6 }, std::byte{ 0xB5 },
        std::byte{ 0x51 }, std::byte{ 0x57 }, std::byte{ 0x71 }, std::byte{ 0xDD }, std::byte{ 0xFA },
        std::byte{ 0xC7 }, std::byte{ 0x2F }, std::byte{ 0x2A }, std::byte{ 0xEF }, std::byte{ 0xCF },
        std::byte{ 0xA8 }, std::byte{ 0xB1 },
    };
    const auto authDigest{ api::makeAuthHmac(
      authSecret, serverNonce, clientNonce, clientMajor, clientMinor, serverMajor, serverMinor) };
    EXPECT_TRUE(api::constantTimeEqual(authDigest, authExpected));

    auto tamperedSecret{ authSecret };
    tamperedSecret[0] ^= std::byte{ 1U };
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        tamperedSecret, serverNonce, clientNonce, clientMajor, clientMinor, serverMajor, serverMinor),
      authDigest));
    auto tamperedServerNonce{ serverNonce };
    tamperedServerNonce[0] ^= std::byte{ 1U };
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        authSecret, tamperedServerNonce, clientNonce, clientMajor, clientMinor, serverMajor, serverMinor),
      authDigest));
    auto tamperedClientNonce{ clientNonce };
    tamperedClientNonce[0] ^= std::byte{ 1U };
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        authSecret, serverNonce, tamperedClientNonce, clientMajor, clientMinor, serverMajor, serverMinor),
      authDigest));
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        authSecret, serverNonce, clientNonce, clientMajor ^ 1U, clientMinor, serverMajor, serverMinor),
      authDigest));
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        authSecret, serverNonce, clientNonce, clientMajor, clientMinor ^ 1U, serverMajor, serverMinor),
      authDigest));
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        authSecret, serverNonce, clientNonce, clientMajor, clientMinor, serverMajor ^ 1U, serverMinor),
      authDigest));
    EXPECT_FALSE(api::constantTimeEqual(
      api::makeAuthHmac(
        authSecret, serverNonce, clientNonce, clientMajor, clientMinor, serverMajor, serverMinor ^ 1U),
      authDigest));
}

TEST(ClientApiGolden, FourNormativeVectorsEncodeAndDecode)
{
    namespace api = svx::api::client;

    api::Hello hello{};
    hello.capabilities = 1U;
    hello.clientName.fill('\0');
    std::memcpy(hello.clientName.data(), "Milestone3Client", 16U);
    std::array<std::byte, 64> helloFrame{};
    const auto helloEncoded{ api::encodeFrame(hello, 1U, helloFrame) };
    ASSERT_EQ(api::EncodeError::None, helloEncoded.error);
    ASSERT_EQ(64U, helloEncoded.bytesWritten);
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable golden wire vector
    const std::array<std::uint8_t, 64> helloGolden{
        0x53, 0x56, 0x58, 0x44, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0xF8, 0x64, 0x8A, 0x87, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x4D, 0x69, 0x6C, 0x65, 0x73, 0x74, 0x6F, 0x6E, 0x65, 0x33, 0x43, 0x6C, 0x69, 0x65, 0x6E, 0x74,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    for (std::size_t i{}; i < helloGolden.size(); ++i) {
        EXPECT_EQ(std::byte{ helloGolden[i] }, helloFrame[i]) << "Hello byte " << i;
    }
    api::Hello decodedHello{};
    EXPECT_TRUE(api::decodePayload(std::span<const std::byte>{ helloFrame }.subspan(24U, 40U), decodedHello));
    EXPECT_TRUE(equalFieldwise(hello, decodedHello));
    {
        std::array<std::byte, 64U> scratch{};
        api::FrameReader reader{ scratch };
        const auto fed{ reader.feed(helloFrame) };
        ASSERT_EQ(api::FrameFeedStatus::FrameReady, fed.status);
        api::Hello readerHello{};
        ASSERT_TRUE(api::decodePayload(fed.frame.payload, readerHello));
        EXPECT_TRUE(equalFieldwise(hello, readerHello));
    }

    api::HelloAck ack{};
    ack.authRequired = false;
    ack.trustClass = api::TrustClass::Usb;
    ack.sessionId = 0x1122334455667788ULL;
    ack.authNonce.fill(std::byte{});
    ack.keepaliveTimeoutMs = api::SESSION_TIMEOUT_MS;
    std::array<std::byte, 56> ackFrame{};
    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ack, 2U, ackFrame).error);
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable golden wire vector
    const std::array<std::uint8_t, 56> ackGolden{ 0x53, 0x56, 0x58, 0x44, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00,
                                                  0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
                                                  0xBD, 0x24, 0xFD, 0x19, 0x00, 0x01, 0x00, 0x00, 0x88, 0x77,
                                                  0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x00, 0x00, 0x00, 0x00,
                                                  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                                  0x00, 0x00, 0x88, 0x13, 0x00, 0x00 };
    for (std::size_t i{}; i < ackGolden.size(); ++i) {
        EXPECT_EQ(std::byte{ ackGolden[i] }, ackFrame[i]) << "HelloAck byte " << i;
    }
    api::HelloAck decodedAck{};
    ASSERT_TRUE(api::decodePayload(std::span<const std::byte>{ ackFrame }.subspan(24U, 32U), decodedAck));
    EXPECT_TRUE(equalFieldwise(ack, decodedAck));
    {
        std::array<std::byte, 32U> scratch{};
        api::FrameReader reader{ scratch };
        const auto fed{ reader.feed(ackFrame) };
        ASSERT_EQ(api::FrameFeedStatus::FrameReady, fed.status);
        api::HelloAck readerAck{};
        ASSERT_TRUE(api::decodePayload(fed.frame.payload, readerAck));
        EXPECT_TRUE(equalFieldwise(ack, readerAck));
    }

    api::Nack incompatible{
        .reason = api::NackReason::Incompatible,
        .rejectedMsgType = static_cast<std::uint16_t>(api::MessageType::Hello),
        .requestSeq = 1U,
        .detail = 0U,
    };
    std::array<std::byte, 36> nackFrame{};
    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(incompatible, 3U, nackFrame).error);
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable golden wire vector
    const std::array<std::uint8_t, 36> nackGolden{ 0x53, 0x56, 0x58, 0x44, 0x01, 0x00, 0x00, 0x00, 0x0B,
                                                   0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x03, 0x00,
                                                   0x00, 0x00, 0xEF, 0x67, 0x7B, 0x98, 0x01, 0x00, 0x01,
                                                   0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    for (std::size_t i{}; i < nackGolden.size(); ++i) {
        EXPECT_EQ(std::byte{ nackGolden[i] }, nackFrame[i]) << "Nack byte " << i;
    }
    api::Nack decodedNack{};
    ASSERT_TRUE(api::decodePayload(std::span<const std::byte>{ nackFrame }.subspan(24U, 12U), decodedNack));
    EXPECT_TRUE(equalFieldwise(incompatible, decodedNack));
    {
        std::array<std::byte, 12U> scratch{};
        api::FrameReader reader{ scratch };
        const auto fed{ reader.feed(nackFrame) };
        ASSERT_EQ(api::FrameFeedStatus::FrameReady, fed.status);
        api::Nack readerNack{};
        ASSERT_TRUE(api::decodePayload(fed.frame.payload, readerNack));
        EXPECT_TRUE(equalFieldwise(incompatible, readerNack));
    }

    api::Ping ping{ .senderMonotonicMs = 0x0102030405060708ULL };
    std::array<std::byte, 32> pingFrame{};
    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ping, 4U, pingFrame).error);
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable golden wire vector
    const std::array<std::uint8_t, 32> pingGolden{ 0x53, 0x56, 0x58, 0x44, 0x01, 0x00, 0x00, 0x00,
                                                   0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00,
                                                   0x04, 0x00, 0x00, 0x00, 0x1C, 0x02, 0xF9, 0x26,
                                                   0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01 };
    for (std::size_t i{}; i < pingGolden.size(); ++i) {
        EXPECT_EQ(std::byte{ pingGolden[i] }, pingFrame[i]) << "Ping byte " << i;
    }
    api::Ping decodedPing{};
    ASSERT_TRUE(api::decodePayload(std::span<const std::byte>{ pingFrame }.subspan(24U, 8U), decodedPing));
    EXPECT_TRUE(equalFieldwise(ping, decodedPing));
    {
        std::array<std::byte, 8U> scratch{};
        api::FrameReader reader{ scratch };
        const auto fed{ reader.feed(pingFrame) };
        ASSERT_EQ(api::FrameFeedStatus::FrameReady, fed.status);
        api::Ping readerPing{};
        ASSERT_TRUE(api::decodePayload(fed.frame.payload, readerPing));
        EXPECT_TRUE(equalFieldwise(ping, readerPing));
    }
}

TEST(ClientApiMessages, AllV1MessagesRoundTripAndFieldBounds)
{
    namespace api = svx::api::client;

    api::Hello hello{};
    hello.capabilities = 7U;
    hello.clientName.fill('\0');
    std::memcpy(hello.clientName.data(), "client", 6U);
    EXPECT_TRUE(roundTrip(hello));
    api::Hello spaceOnly{};
    spaceOnly.clientName.fill('\0');
    spaceOnly.clientName[0] = ' ';
    std::array<std::byte, api::Hello::WIRE_SIZE> helloBytes{};
    EXPECT_FALSE(api::encodePayload(spaceOnly, helloBytes));
    EXPECT_TRUE(roundTrip(api::HelloAck{ .authRequired = false,
                                         .trustClass = api::TrustClass::Usb,
                                         .sessionId = 123U,
                                         .authNonce = {},
                                         .keepaliveTimeoutMs = api::SESSION_TIMEOUT_MS }));
    EXPECT_TRUE(roundTrip(api::PairingRequest{ .displayCodeId = 42U }));
    EXPECT_TRUE(roundTrip(api::PairingResult{ .displayCodeId = 42U, .approved = false }));
    EXPECT_TRUE(roundTrip(api::AuthResponse{}));
    EXPECT_TRUE(roundTrip(api::AuthResult{ .authenticated = true,
                                           .role = api::ClientRole::Observer,
                                           .sessionTimeoutMs = api::SESSION_TIMEOUT_MS }));
    EXPECT_TRUE(roundTrip(api::Ping{ .senderMonotonicMs = 1U }));
    EXPECT_TRUE(roundTrip(api::Pong{ .senderMonotonicMs = 2U }));
    EXPECT_TRUE(roundTrip(api::AcquireControl{ .requestedLeaseMs = 5000U }));
    EXPECT_TRUE(roundTrip(api::ReleaseControl{ .leaseId = 9U }));
    EXPECT_TRUE(roundTrip(api::Nack{ .reason = api::NackReason::InvalidPayload,
                                     .rejectedMsgType = 0x0010U,
                                     .requestSeq = 77U,
                                     .detail = 3U }));
    EXPECT_TRUE(
      roundTrip(api::ShutdownNotice{ .reason = 1U, .graceMs = 100U, .deadlineMonotonicMs = 123456U }));
    EXPECT_TRUE(roundTrip(api::StartScan{ .scanId = 1U,
                                          .scanMode = 1U,
                                          .requestedViews = 720U,
                                          .settleMs = 100U,
                                          .turntableStartMdeg = -360000,
                                          .turntableEndMdeg = 720000,
                                          .tiltStartMdeg = -45000,
                                          .tiltEndMdeg = 90000 }));
    EXPECT_TRUE(roundTrip(api::AbortScan{ .scanId = 1U }));
    EXPECT_TRUE(roundTrip(api::HomeAll{ .timeoutMs = 1000U }));
    EXPECT_TRUE(roundTrip(api::SetLed{ .pwmPermille = 1000U }));
    EXPECT_TRUE(roundTrip(api::RunCompare{ .meshId = 11U, .cadId = 12U }));
    EXPECT_TRUE(roundTrip(api::SubscribePreview{ .enabled = true, .maxFps = 5U, .jpegQuality = 100U }));
    EXPECT_TRUE(roundTrip(api::CadUploadBegin{
      .transferId = 1U, .totalBytes = 1024U, .sourceCrc32c = 0x12345678U, .fileExtension = 1U }));
    EXPECT_TRUE(roundTrip(api::MeshDownloadRequest{ .meshId = 5U, .requestedAttributes = 7U }));
    EXPECT_TRUE(roundTrip(
      api::ExportRequest{ .objectId = 5U, .exportFormat = api::ExportFormat::Stl, .withDeviation = true }));
    api::Status status{};
    status.state = 1U;
    status.scanId = 3U;
    status.completedViews = 4U;
    status.totalViews = 10U;
    status.progressPermille = 400U;
    status.uptimeMs = 1234U;
    status.currentOperation.fill('\0');
    std::memcpy(status.currentOperation.data(), "SCAN", 4U);
    EXPECT_TRUE(roundTrip(status));
    status.currentOperation[0] = static_cast<char>(0x80U);
    std::array<std::byte, api::Status::WIRE_SIZE> statusBytes{};
    EXPECT_FALSE(api::encodePayload(status, statusBytes));

    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable payload fixture
    std::array<std::byte, 3> jpeg{ std::byte{ 0xFF }, std::byte{ 0xD8 }, std::byte{ 0xFF } };
    api::PreviewFrame preview{ .frameId = 7U, .jpegBytes = jpeg };
    std::array<std::byte, 64> previewFrame{};
    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(preview, 8U, previewFrame).error);
    api::PreviewFrame decodedPreview{};
    ASSERT_TRUE(
      api::decodePayload(std::span<const std::byte>{ previewFrame }.subspan(24U, 11U), decodedPreview));
    EXPECT_EQ(7U, decodedPreview.frameId);
    EXPECT_EQ(jpeg.size(), decodedPreview.jpegBytes.size());
    EXPECT_TRUE(equalFieldwise(preview, decodedPreview));

    api::Event event{
        .eventCode = 1U, .severity = 2U, .relatedObjectId = 3U, .timestampMs = 4U, .detail = -5L
    };
    EXPECT_TRUE(roundTrip(event));
    event.text[0] = static_cast<char>(0x80U);
    std::array<std::byte, api::Event::WIRE_SIZE> eventBytes{};
    EXPECT_FALSE(api::encodePayload(event, eventBytes));
    EXPECT_TRUE(roundTrip(api::ScanResult{
      .scanId = 1U, .meshId = 2U, .outcome = 1U, .vertexCount = 100U, .triangleCount = 200U }));
    EXPECT_TRUE(roundTrip(api::CompareResult{ .meshId = 1U,
                                              .cadId = 2U,
                                              .minMm = -1.0F,
                                              .maxMm = 2.0F,
                                              .meanMm = 0.25F,
                                              .rmsMm = 0.5F,
                                              .standardDeviationMm = 0.75F,
                                              .correspondences = 99U }));
    EXPECT_TRUE(roundTrip(
      api::CadUploadResult{ .transferId = 1U, .outcome = 1U, .cadId = 2U, .bytesAccepted = 1024U }));
    EXPECT_TRUE(roundTrip(
      api::BulkBegin{ .transferId = 1U, .bulkKind = api::BulkKind::MeshDownload, .totalBytes = 48U }));
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable payload fixture
    std::array<std::byte, 4> chunkData{ std::byte{ 1 }, std::byte{ 2 }, std::byte{ 3 }, std::byte{ 4 } };
    api::BulkChunk chunk{ .transferId = 1U, .offset = 0U, .data = chunkData };
    std::array<std::byte, 44> chunkFrame{};
    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(chunk, 9U, chunkFrame).error);
    api::BulkChunk decodedChunk{};
    ASSERT_TRUE(api::decodePayload(std::span<const std::byte>{ chunkFrame }.subspan(24U, 20U), decodedChunk));
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable decoded fixture
    const std::array<std::byte, 4> decodedChunkBytes{
        decodedChunk.data[0], decodedChunk.data[1], decodedChunk.data[2], decodedChunk.data[3]
    };
    EXPECT_EQ(chunkData, decodedChunkBytes);
    EXPECT_TRUE(equalFieldwise(chunk, decodedChunk));
    EXPECT_TRUE(roundTrip(api::BulkEnd{ .transferId = 1U, .totalBytes = 48U, .totalCrc32c = 0x12345678U }));
    std::array<std::byte, api::BulkEnd::WIRE_SIZE> bulkEndBytes{};
    EXPECT_FALSE(api::encodePayload(api::BulkEnd{}, bulkEndBytes));
    ASSERT_TRUE(api::encodePayload(
      api::BulkEnd{ .transferId = 1U, .totalBytes = 48U, .totalCrc32c = 0x12345678U }, bulkEndBytes));
    api::writeU32LE(std::span<std::byte>{ bulkEndBytes }.first(4U), 0U);
    api::BulkEnd decodedBulkEnd{};
    EXPECT_FALSE(api::decodePayload(bulkEndBytes, decodedBulkEnd));
    EXPECT_TRUE(roundTrip(api::BulkCancel{ .transferId = 1U, .reason = 1U, .bytesAccepted = 12U }));
    const api::MeshDescriptor meshDescriptor{
        .meshId = 1U,
        .vertexCount = 1U,
        .triangleCount = 1U,
        .attributeMask = 7U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0.0F, 0.0F, 0.0F },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 1.0F, 1.0F, 1.0F }
    };
    std::array<std::byte, 48> meshDescriptorBytes{};
    EXPECT_TRUE(api::encodePayload(meshDescriptor, meshDescriptorBytes));
    api::MeshDescriptor decodedMeshDescriptor{};
    EXPECT_TRUE(api::decodePayload(meshDescriptorBytes, decodedMeshDescriptor));
    EXPECT_TRUE(equalFieldwise(meshDescriptor, decodedMeshDescriptor));

    std::array<std::byte, 8> controlBytes{};
    std::array<std::byte, 16> previewBytes{};
    std::array<std::byte, 32> scanAndUploadBytes{};
    EXPECT_FALSE(api::encodePayload(api::AcquireControl{ 0U }, controlBytes));
    EXPECT_FALSE(api::encodePayload(api::AcquireControl{ 5001U }, controlBytes));
    EXPECT_FALSE(api::encodePayload(api::SubscribePreview{ true, 6U, 50U }, previewBytes));
    EXPECT_FALSE(api::encodePayload(api::SubscribePreview{ true, 5U, 101U }, previewBytes));
    EXPECT_FALSE(api::encodePayload(api::CadUploadBegin{ 1U, 1U, 0U, 2U }, scanAndUploadBytes));
    EXPECT_FALSE(api::encodePayload(api::CadUploadBegin{ 1U, api::MAX_CAD_UPLOAD_BYTES + 1U, 0U, 1U },
                                    scanAndUploadBytes));
    EXPECT_FALSE(api::encodePayload(api::StartScan{ 1U, 1U, 0U, 0U, 0, 0, 0, 0 }, scanAndUploadBytes));
    EXPECT_FALSE(api::encodePayload(api::StartScan{ 1U, 1U, 721U, 0U, 0, 0, 0, 0 }, scanAndUploadBytes));
}

TEST(ClientApiFrameReader, ByteWiseSplitAndBackToBackFrames)
{
    namespace api = svx::api::client;
    std::array<std::byte, 32> pingFrame{};
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(api::Ping{ .senderMonotonicMs = 77U }, 11U, pingFrame).error);
    std::array<std::byte, 8> scratch{};
    api::FrameReader reader{ scratch };

    api::FeedResult result{};
    for (std::size_t i{}; i < pingFrame.size(); ++i) {
        result = reader.feed(std::span<const std::byte>{ pingFrame }.subspan(i, 1U));
    }
    ASSERT_EQ(api::FrameFeedStatus::FrameReady, result.status);
    api::Ping ping{};
    ASSERT_TRUE(api::decodePayload(result.frame.payload, ping));
    EXPECT_EQ(77U, ping.senderMonotonicMs);

    reader.reset();
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable split-offset table
    const std::array<std::size_t, 6> cuts{ 1U, 7U, 13U, 20U, 23U, 32U };
    std::size_t begin{};
    for (const auto end : cuts) {
        result = reader.feed(std::span<const std::byte>{ pingFrame }.subspan(begin, end - begin));
        begin = end;
        if (result.status == api::FrameFeedStatus::FrameReady) {
            break;
        }
        ASSERT_EQ(api::FrameFeedStatus::NeedMore, result.status);
    }
    EXPECT_EQ(api::FrameFeedStatus::FrameReady, result.status);

    std::array<std::byte, 64> coalesced{};
    ASSERT_EQ(
      api::EncodeError::None,
      api::encodeFrame(api::Ping{ .senderMonotonicMs = 1U }, 1U, std::span<std::byte>{ coalesced }.first(32U))
        .error);
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(
                api::Pong{ .senderMonotonicMs = 2U }, 2U, std::span<std::byte>{ coalesced }.subspan(32U, 32U))
                .error);
    reader.reset();
    result = reader.feed(std::span<const std::byte>{ coalesced }.first(32U));
    ASSERT_EQ(api::FrameFeedStatus::FrameReady, result.status);
    EXPECT_EQ(1U, result.frame.header.seq);
    result = reader.feed(std::span<const std::byte>{ coalesced }.subspan(32U, 32U));
    ASSERT_EQ(api::FrameFeedStatus::FrameReady, result.status);
    EXPECT_EQ(2U, result.frame.header.seq);
}

TEST(ClientApiFrameReader, ErrorClassificationAndVersioning)
{
    namespace api = svx::api::client;
    std::array<std::byte, 32> scratch{};
    std::array<std::byte, 32> raw{};
    api::Ping ping{ .senderMonotonicMs = 1U };
    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ping, 1U, raw).error);

    raw[0] = std::byte{ 'X' };
    api::FrameReader badMagic{ scratch };
    EXPECT_EQ(api::DecodeError::InvalidMagic, badMagic.feed(raw).error);

    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ping, 1U, raw).error);
    api::writeU16LE(std::span<std::byte>{ raw }.subspan(4U, 2U), 2U);
    api::FrameReader mismatch{ scratch };
    const auto mismatchResult{ mismatch.feed(raw) };
    EXPECT_EQ(api::DecodeError::IncompatibleVersion, mismatchResult.error);
    api::FrameHeader mismatchHeader{};
    ASSERT_TRUE(api::decodeHeader(raw, mismatchHeader));
    const auto madeIncompatible{ api::makeNack(mismatchHeader, api::NackReason::Incompatible, 123U) };
    EXPECT_EQ(api::NackReason::Incompatible, madeIncompatible.reason);
    EXPECT_EQ(static_cast<std::uint16_t>(mismatchHeader.msgType), madeIncompatible.rejectedMsgType);
    EXPECT_EQ(mismatchHeader.seq, madeIncompatible.requestSeq);
    EXPECT_EQ(123U, madeIncompatible.detail);
    std::array<std::byte, 36U> incompatibleFrame{};
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(madeIncompatible, mismatchHeader.seq, incompatibleFrame).error);
    api::Nack decodedIncompatible{};
    ASSERT_TRUE(api::decodePayload(
      std::span<const std::byte>{ incompatibleFrame }.subspan(api::HEADER_SIZE, api::Nack::WIRE_SIZE),
      decodedIncompatible));
    EXPECT_TRUE(equalFieldwise(madeIncompatible, decodedIncompatible));
    EXPECT_TRUE(api::shouldNackIncomingType(mismatchHeader.msgType));
    EXPECT_FALSE(api::shouldNackIncomingType(api::MessageType::Nack));

    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ping, 1U, raw).error);
    api::writeU16LE(std::span<std::byte>{ raw }.subspan(10U, 2U), 1U);
    api::FrameReader flags{ scratch };
    EXPECT_EQ(api::DecodeError::InvalidFlags, flags.feed(raw).error);

    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ping, 1U, raw).error);
    api::writeU32LE(std::span<std::byte>{ raw }.subspan(12U, 4U), 0xFFFFFFFFU);
    api::FrameReader huge{ scratch };
    EXPECT_EQ(api::DecodeError::ResourceLimit, huge.feed(raw).error);

    ASSERT_EQ(api::EncodeError::None, api::encodeFrame(ping, 1U, raw).error);
    raw[20] ^= std::byte{ 1U };
    api::FrameReader crcReader{ scratch };
    EXPECT_EQ(api::DecodeError::CrcMismatch, crcReader.feed(raw).error);

    std::array<std::byte, 32> unknown{};
    api::FrameHeader unknownHeader{
        .magic = api::FRAME_MAGIC_BYTES,
        .versionMajor = api::API_VERSION_MAJOR,
        .versionMinor = api::API_VERSION_MINOR,
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- intentional unknown wire type
        .msgType = static_cast<api::MessageType>(0x00FEU),
        .flags = 0U,
        .payloadLen = 1U,
        .seq = 42U,
        .crc32c = 0U
    };
    // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable one-byte fixture
    unknownHeader.crc32c = api::crc32c(std::array<std::byte, 1>{ std::byte{ 0xAA } });
    ASSERT_TRUE(api::encodeHeader(unknownHeader, unknown));
    unknown[24] = std::byte{ 0xAA };
    api::FrameReader unknownReader{ scratch };
    const auto unknownResult{ unknownReader.feed(std::span<const std::byte>{ unknown }.first(25U)) };
    EXPECT_EQ(api::FrameFeedStatus::Error, unknownResult.status);
    EXPECT_EQ(api::DecodeError::UnknownType, unknownResult.error);
    const auto latchedResult{ unknownReader.feed(raw) };
    EXPECT_EQ(api::FrameFeedStatus::Error, latchedResult.status);
    EXPECT_EQ(api::DecodeError::UnknownType, latchedResult.error);
    EXPECT_EQ(0U, latchedResult.bytesConsumed);
    EXPECT_EQ(42U, unknownReader.header().seq);
    unknownReader.reset();
    EXPECT_EQ(api::DecodeError::None, unknownReader.feed({}).error);
    const auto madeUnsupported{ api::makeNack(unknownHeader, api::NackReason::Unsupported, 7U) };
    EXPECT_EQ(api::NackReason::Unsupported, madeUnsupported.reason);
    EXPECT_EQ(0x00FEU, madeUnsupported.rejectedMsgType);
    EXPECT_EQ(42U, madeUnsupported.requestSeq);
    EXPECT_EQ(7U, madeUnsupported.detail);
    std::array<std::byte, 36U> unsupportedFrame{};
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(madeUnsupported, unknownHeader.seq, unsupportedFrame).error);
    api::Nack decodedUnsupported{};
    ASSERT_TRUE(api::decodePayload(
      std::span<const std::byte>{ unsupportedFrame }.subspan(api::HEADER_SIZE, api::Nack::WIRE_SIZE),
      decodedUnsupported));
    EXPECT_TRUE(equalFieldwise(madeUnsupported, decodedUnsupported));
}

TEST(ClientApiFrameReader, LatchedErrorsPreserveStateAndResetRecovers)
{
    namespace api = svx::api::client;
    std::array<std::byte, 64U> valid{};
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(api::Ping{ .senderMonotonicMs = 77U }, 11U, valid).error);

    // NOLINTNEXTLINE(custom-brace-initialization) -- direct brace initialization is inappropriate here
    const auto checkLatch = [&valid](std::array<std::byte, 64U>& malformed, const api::DecodeError expected) {
        std::array<std::byte, 8U> scratch{};
        scratch.fill(std::byte{ 0x5AU });
        api::FrameReader reader{ scratch };
        const auto first{ reader.feed(malformed) };
        EXPECT_EQ(api::FrameFeedStatus::Error, first.status);
        EXPECT_EQ(expected, first.error);
        const auto preservedHeader{ reader.header() };
        scratch.fill(std::byte{ 0xA5U });
        const auto latched{ reader.feed(valid) };
        EXPECT_EQ(api::FrameFeedStatus::Error, latched.status);
        EXPECT_EQ(expected, latched.error);
        EXPECT_EQ(0U, latched.bytesConsumed);
        EXPECT_EQ(preservedHeader.seq, reader.header().seq);
        for (const auto byte : scratch) {
            EXPECT_EQ(std::byte{ 0xA5U }, byte);
        }
        reader.reset();
        EXPECT_EQ(api::DecodeError::None, reader.feed({}).error);
        const auto recovered{ reader.feed(valid) };
        EXPECT_EQ(api::FrameFeedStatus::FrameReady, recovered.status);
        EXPECT_EQ(11U, recovered.frame.header.seq);
    };

    std::array<std::byte, 64U> malformed{ valid };
    malformed[0] = std::byte{ 'X' };
    checkLatch(malformed, api::DecodeError::InvalidMagic);

    malformed = valid;
    api::writeU16LE(std::span<std::byte>{ malformed }.subspan(4U, 2U), 2U);
    checkLatch(malformed, api::DecodeError::IncompatibleVersion);

    malformed = valid;
    api::writeU16LE(std::span<std::byte>{ malformed }.subspan(10U, 2U), 1U);
    checkLatch(malformed, api::DecodeError::InvalidFlags);

    malformed = valid;
    api::writeU32LE(std::span<std::byte>{ malformed }.subspan(12U, 4U), 0xFFFFFFFFU);
    checkLatch(malformed, api::DecodeError::ResourceLimit);

    malformed = valid;
    malformed[20U] ^= std::byte{ 1U };
    checkLatch(malformed, api::DecodeError::CrcMismatch);

    std::array<std::byte, 25U> unknown{};
    api::FrameHeader unknownHeader{
        .magic = api::FRAME_MAGIC_BYTES,
        .versionMajor = api::API_VERSION_MAJOR,
        .versionMinor = api::API_VERSION_MINOR,
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- intentional unknown wire type
        .msgType = static_cast<api::MessageType>(0x00FEU),
        .flags = 0U,
        .payloadLen = 1U,
        .seq = 42U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable one-byte fixture
        .crc32c = api::crc32c(std::array<std::byte, 1U>{ std::byte{ 0xAAU } }),
    };
    ASSERT_TRUE(api::encodeHeader(unknownHeader, unknown));
    unknown[24U] = std::byte{ 0xAAU };
    std::array<std::byte, 64U> unknownExpanded{};
    std::ranges::copy(unknown, unknownExpanded.begin());
    checkLatch(unknownExpanded, api::DecodeError::UnknownType);
}

TEST(ClientApiFrameReader, PerTypeHeaderCapsAndPayloadValidation)
{
    namespace api = svx::api::client;
    std::array<std::byte, 24U> pingHeader{};
    api::FrameHeader pingHeaderFields{
        .magic = api::FRAME_MAGIC_BYTES,
        .versionMajor = api::API_VERSION_MAJOR,
        .versionMinor = api::API_VERSION_MINOR,
        .msgType = api::MessageType::Ping,
        .flags = 0U,
        .payloadLen = 9U,
        .seq = 1U,
        .crc32c = 0U,
    };
    ASSERT_TRUE(api::encodeHeader(pingHeaderFields, pingHeader));
    std::array<std::byte, 32U> scratch{};
    ScopedAllocGuard pingGuard{};
    api::FrameReader pingReader{ scratch };
    const auto pingResult{ pingReader.feed(pingHeader) };
    EXPECT_EQ(0U, ScopedAllocGuard::count());
    EXPECT_EQ(api::DecodeError::ResourceLimit, pingResult.error);
    EXPECT_EQ(api::HEADER_SIZE, pingResult.bytesConsumed);

    std::array<std::byte, 24U> unknownHeader{};
    api::FrameHeader unknownHeaderFields{
        .magic = api::FRAME_MAGIC_BYTES,
        .versionMajor = api::API_VERSION_MAJOR,
        .versionMinor = api::API_VERSION_MINOR,
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- intentional unknown wire type
        .msgType = static_cast<api::MessageType>(0x00FEU),
        .flags = 0U,
        .payloadLen = 65'537U,
        .seq = 2U,
        .crc32c = 0U,
    };
    ASSERT_TRUE(api::encodeHeader(unknownHeaderFields, unknownHeader));
    ScopedAllocGuard unknownGuard{};
    api::FrameReader unknownReader{ scratch };
    const auto unknownResult{ unknownReader.feed(unknownHeader) };
    EXPECT_EQ(0U, ScopedAllocGuard::count());
    EXPECT_EQ(api::DecodeError::ResourceLimit, unknownResult.error);
    EXPECT_EQ(api::HEADER_SIZE, unknownResult.bytesConsumed);

    std::array<std::byte, api::StartScan::WIRE_SIZE> startScanBytes{};
    ASSERT_TRUE(api::encodePayload(api::StartScan{ .scanId = 1U,
                                                   .scanMode = 1U,
                                                   .requestedViews = 1U,
                                                   .settleMs = 0U,
                                                   .turntableStartMdeg = 0,
                                                   .turntableEndMdeg = 0,
                                                   .tiltStartMdeg = 0,
                                                   .tiltEndMdeg = 0 },
                                   startScanBytes));
    api::writeU16LE(std::span<std::byte>{ startScanBytes }.subspan(14U, 2U), 1U);
    api::StartScan startScan{};
    EXPECT_FALSE(api::decodePayload(startScanBytes, startScan));

    std::array<std::byte, api::SubscribePreview::WIRE_SIZE> subscribeBytes{};
    ASSERT_TRUE(api::encodePayload(api::SubscribePreview{ .enabled = true, .maxFps = 1U, .jpegQuality = 50U },
                                   subscribeBytes));
    api::writeU32LE(std::span<std::byte>{ subscribeBytes }.first(4U), 2U);
    api::SubscribePreview subscribe{};
    EXPECT_FALSE(api::decodePayload(subscribeBytes, subscribe));

    std::array<std::byte, api::CadUploadBegin::WIRE_SIZE> cadBytes{};
    ASSERT_TRUE(api::encodePayload(
      api::CadUploadBegin{ .transferId = 1U, .totalBytes = 1U, .sourceCrc32c = 0U, .fileExtension = 1U },
      cadBytes));
    api::writeU32LE(std::span<std::byte>{ cadBytes }.subspan(4U, 4U), 1U);
    api::CadUploadBegin cad{};
    EXPECT_FALSE(api::decodePayload(cadBytes, cad));

    std::array<std::byte, api::HelloAck::WIRE_SIZE> ackBytes{};
    ASSERT_TRUE(api::encodePayload(api::HelloAck{ .authRequired = false,
                                                  .trustClass = api::TrustClass::Usb,
                                                  .sessionId = 1U,
                                                  .authNonce = {},
                                                  .keepaliveTimeoutMs = api::SESSION_TIMEOUT_MS },
                                   ackBytes));
    ackBytes[12U] = std::byte{ 1U };
    api::HelloAck ack{};
    EXPECT_FALSE(api::decodePayload(ackBytes, ack));

    std::array<std::byte, api::MeshDescriptor::WIRE_SIZE> emptyMeshBytes{};
    ASSERT_TRUE(api::encodePayload(
      api::MeshDescriptor{
        .meshId = 1U,
        .vertexCount = 0U,
        .triangleCount = 0U,
        .attributeMask = 3U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0.0F, 0.0F, 0.0F },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 0.0F, 0.0F, 0.0F } },
      emptyMeshBytes));
    api::writeU32LE(std::span<std::byte>{ emptyMeshBytes }.subspan(24U, 4U), 0x80000000U);
    api::MeshDescriptor emptyMesh{};
    EXPECT_FALSE(api::decodePayload(emptyMeshBytes, emptyMesh));
}

TEST(ClientApiFrameReader, RejectsInvalidFramesWithZeroAllocations)
{
    namespace api = svx::api::client;
    std::array<std::byte, 32> scratch{};
    std::array<std::byte, 32> frame{};
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(api::Ping{ .senderMonotonicMs = 1U }, 1U, frame).error);

    // NOLINTNEXTLINE(custom-brace-initialization) -- direct brace initialization is inappropriate here
    const auto guardedFeed = [&scratch](const std::span<const std::byte> bytes) {
        api::FrameReader reader{ scratch };
        ScopedAllocGuard guard{};
        const auto result{ reader.feed(bytes) };
        const auto count{ ScopedAllocGuard::count() };
        return std::pair{ count, result.error };
    };

    frame[0] = std::byte{ 'X' };
    auto result{ guardedFeed(frame) };
    EXPECT_EQ(0U, result.first);

    frame[0] = std::byte{ 'S' };
    api::writeU16LE(std::span<std::byte>{ frame }.subspan(4U, 2U), 2U);
    result = guardedFeed(frame);
    EXPECT_EQ(0U, result.first);
    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(api::Ping{ .senderMonotonicMs = 1U }, 1U, frame).error);

    api::writeU16LE(std::span<std::byte>{ frame }.subspan(10U, 2U), 1U);
    result = guardedFeed(frame);
    EXPECT_EQ(0U, result.first);

    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(api::Ping{ .senderMonotonicMs = 1U }, 1U, frame).error);
    api::writeU32LE(std::span<std::byte>{ frame }.subspan(12U, 4U), 0xFFFFFFFFU);
    result = guardedFeed(frame);
    EXPECT_EQ(0U, result.first);

    ASSERT_EQ(api::EncodeError::None,
              api::encodeFrame(api::Ping{ .senderMonotonicMs = 1U }, 1U, frame).error);
    frame[20] ^= std::byte{ 1U };
    result = guardedFeed(frame);
    EXPECT_EQ(0U, result.first);
}

TEST(ClientApiMesh, ValidSplitStreamsEmptyAndTransferCrc)
{
    namespace api = svx::api::client;
    api::MeshDescriptor descriptor{
        .meshId = 1U,
        .vertexCount = 1U,
        .triangleCount = 1U,
        .attributeMask = 7U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0.0F, 0.0F, 0.0F },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 1.0F, 1.0F, 1.0F }
    };
    std::array<std::byte, 76> mesh{};
    ASSERT_TRUE(api::encodePayload(descriptor, std::span<std::byte>{ mesh }.first(48U)));
    api::writeF32LE(std::span<std::byte>{ mesh }.subspan(48U, 4U), 0.25F);
    api::writeF32LE(std::span<std::byte>{ mesh }.subspan(52U, 4U), 0.5F);
    api::writeF32LE(std::span<std::byte>{ mesh }.subspan(56U, 4U), 0.75F);
    api::writeU32LE(std::span<std::byte>{ mesh }.subspan(60U, 4U), 0U);
    api::writeU32LE(std::span<std::byte>{ mesh }.subspan(64U, 4U), 0U);
    api::writeU32LE(std::span<std::byte>{ mesh }.subspan(68U, 4U), 0U);
    api::writeU32LE(std::span<std::byte>{ mesh }.subspan(72U, 4U), 0x7FC00000U); // quiet NaN

    api::MeshStreamValidator validator{ mesh.size() };
    EXPECT_EQ(api::MeshValidationStatus::NeedMore,
              validator.feed(std::span<const std::byte>{ mesh }.first(1U)));
    EXPECT_EQ(api::MeshValidationStatus::NeedMore,
              validator.feed(std::span<const std::byte>{ mesh }.subspan(1U, 47U)));
    EXPECT_EQ(api::MeshValidationStatus::Ready,
              validator.feed(std::span<const std::byte>{ mesh }.subspan(48U)));
    EXPECT_EQ(api::MeshFinishStatus::Ok, validator.finish(api::crc32c(mesh)));
    EXPECT_EQ(mesh.size(), validator.receivedBytes());

    api::MeshDescriptor empty{ .meshId = 2U,
                               .vertexCount = 0U,
                               .triangleCount = 0U,
                               .attributeMask = 3U,
                               .bboxMinMm = {},
                               .bboxMaxMm = {} };
    std::array<std::byte, 48> emptyMesh{};
    ASSERT_TRUE(api::encodePayload(empty, emptyMesh));
    api::MeshStreamValidator emptyValidator{ 48U };
    EXPECT_EQ(api::MeshValidationStatus::Ready, emptyValidator.feed(emptyMesh));
    EXPECT_EQ(api::MeshFinishStatus::Ok, emptyValidator.finish(api::crc32c(emptyMesh)));

    api::MeshStreamValidator badCrc{ mesh.size() };
    EXPECT_EQ(api::MeshValidationStatus::Ready, badCrc.feed(mesh));
    EXPECT_EQ(api::MeshFinishStatus::CrcMismatch, badCrc.finish(api::crc32c(mesh) ^ 1U));

    api::MeshStreamValidator truncated{ emptyMesh.size() };
    EXPECT_EQ(api::MeshValidationStatus::NeedMore,
              truncated.feed(std::span<const std::byte>{ emptyMesh }.first(emptyMesh.size() - 1U)));
    EXPECT_EQ(
      api::MeshFinishStatus::ByteCountMismatch,
      truncated.finish(emptyMesh.size() - 1U,
                       api::crc32c(std::span<const std::byte>{ emptyMesh }.first(emptyMesh.size() - 1U))));
}

TEST(ClientApiMesh, RejectsCapsFormulaIndicesAndInvalidFloats)
{
    namespace api = svx::api::client;
    // NOLINTNEXTLINE(custom-brace-initialization) -- direct brace initialization is inappropriate here
    const auto rawDescriptor = [](const std::uint32_t vertices,
                                  const std::uint32_t triangles,
                                  const std::uint32_t attributeMask,
                                  std::array<std::byte, 48U>& bytes) {
        bytes.fill(std::byte{});
        api::writeU64LE(std::span<std::byte>{ bytes }.first(8U), 1U);
        api::writeU32LE(std::span<std::byte>{ bytes }.subspan(8U, 4U), vertices);
        api::writeU32LE(std::span<std::byte>{ bytes }.subspan(12U, 4U), triangles);
        api::writeU32LE(std::span<std::byte>{ bytes }.subspan(16U, 4U), attributeMask);
        for (std::size_t i{}; i < 3U; ++i) {
            api::writeF32LE(std::span<std::byte>{ bytes }.subspan((24U + (i * 4U)), 4U), 0.0F);
            api::writeF32LE(std::span<std::byte>{ bytes }.subspan((36U + (i * 4U)), 4U), 1.0F);
        }
    };

    std::array<std::byte, 48U> overVertex{};
    rawDescriptor(2'000'001U, 0U, 3U, overVertex);
    api::MeshStreamValidator overVertexValidator{ 48ULL + (2'000'001ULL * 12ULL) };
    EXPECT_EQ(api::MeshValidationStatus::Invalid, overVertexValidator.feed(overVertex));

    std::array<std::byte, 48U> overTriangle{};
    rawDescriptor(1U, 4'000'001U, 3U, overTriangle);
    api::MeshStreamValidator overTriangleValidator{ 48ULL + 12ULL + (4'000'001ULL * 12ULL) };
    EXPECT_EQ(api::MeshValidationStatus::Invalid, overTriangleValidator.feed(overTriangle));

    std::array<std::byte, 48U> exactVertex{};
    rawDescriptor(api::MAX_MESH_VERTICES, 0U, 3U, exactVertex);
    api::MeshStreamValidator exactVertexValidator{
        48ULL + (static_cast<std::uint64_t>(api::MAX_MESH_VERTICES) * 12ULL)
    };
    EXPECT_EQ(api::MeshValidationStatus::NeedMore, exactVertexValidator.feed(exactVertex));

    std::array<std::byte, 48U> exactTriangle{};
    rawDescriptor(1U, api::MAX_MESH_TRIANGLES, 3U, exactTriangle);
    api::MeshStreamValidator exactTriangleValidator{
        48ULL + 12ULL + (static_cast<std::uint64_t>(api::MAX_MESH_TRIANGLES) * 12ULL)
    };
    EXPECT_EQ(api::MeshValidationStatus::NeedMore, exactTriangleValidator.feed(exactTriangle));

    {
        std::array<std::byte, 48> validEmpty{};
        ASSERT_TRUE(api::encodePayload(api::MeshDescriptor{ .meshId = 9U,
                                                            .vertexCount = 0U,
                                                            .triangleCount = 0U,
                                                            .attributeMask = 3U,
                                                            .bboxMinMm = { 0, 0, 0 },
                                                            .bboxMaxMm = { 0, 0, 0 } },
                                       validEmpty));
        api::MeshStreamValidator byteMismatch{ 48U };
        EXPECT_EQ(api::MeshValidationStatus::Ready, byteMismatch.feed(validEmpty));
        EXPECT_EQ(api::MeshFinishStatus::ByteCountMismatch,
                  byteMismatch.finish(49U, api::crc32c(validEmpty)));
        api::MeshStreamValidator crcMismatch{ 48U };
        EXPECT_EQ(api::MeshValidationStatus::Ready, crcMismatch.feed(validEmpty));
        EXPECT_EQ(api::MeshFinishStatus::CrcMismatch, crcMismatch.finish(api::crc32c(validEmpty) ^ 1U));
    }

    // NOLINTNEXTLINE(custom-brace-initialization) -- direct brace initialization is inappropriate here
    const auto rejectedDescriptor = [](api::MeshDescriptor descriptor, std::uint64_t declared) {
        std::array<std::byte, 48> bytes{};
        if (!api::encodePayload(descriptor, bytes)) {
            return api::MeshValidationStatus::Invalid;
        }
        api::MeshStreamValidator validator{ declared };
        return validator.feed(bytes);
    };

    EXPECT_EQ(api::MeshValidationStatus::Invalid,
              rejectedDescriptor(api::MeshDescriptor{ .meshId = 1U,
                                                      .vertexCount = 2000001U,
                                                      .triangleCount = 0U,
                                                      .attributeMask = 3U,
                                                      .bboxMinMm = {},
                                                      .bboxMaxMm = {} },
                                 48U + (2000001ULL * 12ULL)));
    EXPECT_EQ(api::MeshValidationStatus::Invalid,
              rejectedDescriptor(api::MeshDescriptor{ .meshId = 1U,
                                                      .vertexCount = 1U,
                                                      .triangleCount = 4000001U,
                                                      .attributeMask = 3U,
                                                      .bboxMinMm = {},
                                                      .bboxMaxMm = {} },
                                 48U + 12ULL + (4000001ULL * 12ULL)));

    api::MeshDescriptor mismatch{
        .meshId = 1U,
        .vertexCount = 1U,
        .triangleCount = 1U,
        .attributeMask = 3U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0, 0, 0 },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 1, 1, 1 }
    };
    std::array<std::byte, 48> mismatchBytes{};
    ASSERT_TRUE(api::encodePayload(mismatch, mismatchBytes));
    api::MeshStreamValidator formula{ 48U };
    EXPECT_EQ(api::MeshValidationStatus::Invalid, formula.feed(mismatchBytes));

    std::array<std::byte, 72> outOfRange{};
    ASSERT_TRUE(api::encodePayload(mismatch, std::span<std::byte>{ outOfRange }.first(48U)));
    for (std::size_t i{ 48U }; i < 60U; ++i) {
        outOfRange[i] = std::byte{};
    }
    api::writeU32LE(std::span<std::byte>{ outOfRange }.subspan(60U, 4U), 1U);
    api::writeU32LE(std::span<std::byte>{ outOfRange }.subspan(64U, 4U), 0U);
    api::writeU32LE(std::span<std::byte>{ outOfRange }.subspan(68U, 4U), 0U);
    api::MeshStreamValidator indexValidator{ 72U };
    EXPECT_EQ(api::MeshValidationStatus::Invalid,
              indexValidator.feed(std::span<const std::byte>{ outOfRange }));

    api::MeshStreamValidator splitIndexValidator{ 72U };
    EXPECT_EQ(api::MeshValidationStatus::NeedMore,
              splitIndexValidator.feed(std::span<const std::byte>{ outOfRange }.first(62U)));
    EXPECT_EQ(api::MeshValidationStatus::Invalid,
              splitIndexValidator.feed(std::span<const std::byte>{ outOfRange }.subspan(62U)));

    std::array<std::byte, 48> floatDescriptorBytes{};
    api::MeshDescriptor floatDescriptor{
        .meshId = 1U,
        .vertexCount = 1U,
        .triangleCount = 0U,
        .attributeMask = 3U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0, 0, 0 },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 1, 1, 1 }
    };
    ASSERT_TRUE(api::encodePayload(floatDescriptor, floatDescriptorBytes));
    std::array<std::byte, 60> nonFinite{};
    std::ranges::copy(floatDescriptorBytes, nonFinite.begin());
    api::writeU32LE(std::span<std::byte>{ nonFinite }.subspan(48U, 4U), 0x7F800000U);
    api::writeU32LE(std::span<std::byte>{ nonFinite }.subspan(52U, 4U), 0U);
    api::writeU32LE(std::span<std::byte>{ nonFinite }.subspan(56U, 4U), 0U);
    api::MeshStreamValidator finiteValidator{ 60U };
    EXPECT_EQ(api::MeshValidationStatus::Invalid, finiteValidator.feed(nonFinite));

    api::MeshDescriptor deviationDescriptor{
        .meshId = 1U,
        .vertexCount = 1U,
        .triangleCount = 0U,
        .attributeMask = 7U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0, 0, 0 },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 1, 1, 1 }
    };
    std::array<std::byte, 64> deviation{};
    ASSERT_TRUE(api::encodePayload(deviationDescriptor, std::span<std::byte>{ deviation }.first(48U)));
    for (std::size_t i{ 48U }; i < 60U; ++i) {
        deviation[i] = std::byte{};
    }
    api::writeU32LE(std::span<std::byte>{ deviation }.subspan(60U, 4U), 0x7F800001U); // signaling NaN
    api::MeshStreamValidator signaling{ 64U };
    EXPECT_EQ(api::MeshValidationStatus::Invalid, signaling.feed(deviation));

    api::writeU32LE(std::span<std::byte>{ deviation }.subspan(60U, 4U), 0x7FC00001U); // quiet NaN
    api::MeshStreamValidator quiet{ 64U };
    EXPECT_EQ(api::MeshValidationStatus::Ready, quiet.feed(deviation));
}

TEST(ClientApiAllocation, MeshFrameEncodeDecodeStayAllocationFree)
{
    namespace api = svx::api::client;

    std::array<std::byte, 48U> descriptorBytes{};
    api::MeshDescriptor descriptor{
        .meshId = 1U,
        .vertexCount = 0U,
        .triangleCount = 0U,
        .attributeMask = 3U,
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMinMm = { 0.0F, 0.0F, 0.0F },
        // NOLINTNEXTLINE(modernize-use-designated-initializers) -- readable positional bounds
        .bboxMaxMm = { 0.0F, 0.0F, 0.0F },
    };
    ScopedAllocGuard meshGuard{};
    EXPECT_TRUE(api::encodePayload(descriptor, descriptorBytes));
    api::MeshStreamValidator validator{ 48U };
    EXPECT_EQ(api::MeshValidationStatus::Ready, validator.feed(descriptorBytes));
    EXPECT_EQ(api::MeshFinishStatus::Ok, validator.finish(api::crc32c(descriptorBytes)));
    api::MeshDescriptor decodedDescriptor{};
    EXPECT_TRUE(api::decodePayload(descriptorBytes, decodedDescriptor));
    EXPECT_EQ(0U, ScopedAllocGuard::count());

    std::array<std::byte, 32U> frame{};
    ScopedAllocGuard frameGuard{};
    const auto encoded{ api::encodeFrame(api::Ping{ .senderMonotonicMs = 123U }, 4U, frame) };
    EXPECT_EQ(api::EncodeError::None, encoded.error);
    std::array<std::byte, 8U> scratch{};
    api::FrameReader reader{ scratch };
    const auto fed{ reader.feed(frame) };
    EXPECT_EQ(api::FrameFeedStatus::FrameReady, fed.status);
    api::Ping ping{};
    EXPECT_TRUE(api::decodePayload(fed.frame.payload, ping));
    EXPECT_EQ(123U, ping.senderMonotonicMs);
    EXPECT_EQ(0U, ScopedAllocGuard::count());
}

TEST(ClientApiFuzz, DeterministicStreamsNeverCrashOrAllocate)
{
    namespace api = svx::api::client;
    Prng prng{ 0xD15EA5EULL };
    std::array<std::byte, 4096> scratchStorage{};
    std::array<std::byte, 4096> input{};
    std::uint64_t crcAcceptCount{};
    for (std::size_t iteration{}; iteration < 250'000U; ++iteration) {
        const std::size_t length{ 1U + (prng.next() % input.size()) };
        for (std::size_t i{}; i < length; ++i) {
            input[i] = std::byte{ static_cast<unsigned char>(prng.next()) };
        }
        if (iteration % 17U == 0U && length >= 24U) {
            std::memcpy(input.data(), api::FRAME_MAGIC_BYTES.data(), 4U);
            api::writeU16LE(std::span<std::byte>{ input }.subspan(4U, 2U), api::API_VERSION_MAJOR);
            api::writeU16LE(std::span<std::byte>{ input }.subspan(6U, 2U), 0U);
            api::writeU16LE(std::span<std::byte>{ input }.subspan(8U, 2U),
                            static_cast<std::uint16_t>(api::MessageType::Ping));
            api::writeU16LE(std::span<std::byte>{ input }.subspan(10U, 2U), 0U);
            api::writeU32LE(std::span<std::byte>{ input }.subspan(12U, 4U), 8U);
            api::writeU32LE(std::span<std::byte>{ input }.subspan(16U, 4U),
                            static_cast<std::uint32_t>(iteration));
            api::writeU32LE(std::span<std::byte>{ input }.subspan(20U, 4U),
                            api::crc32c(std::span<const std::byte>{ input }.subspan(24U, 8U)));
        }

        ScopedAllocGuard guard{};
        api::FrameReader reader{ std::span<std::byte>{ scratchStorage }.first(4096U) };
        for (std::size_t offset{}; offset < length;) {
            const std::size_t chunk{ 1U + (prng.next() % 31U) };
            const auto result{ reader.feed(
              std::span<const std::byte>{ input }.subspan(offset, std::min(chunk, length - offset))) };
            if (result.status == api::FrameFeedStatus::FrameReady &&
                api::crc32c(result.frame.payload) == result.frame.header.crc32c) {
                ++crcAcceptCount;
            }
            if (result.status == api::FrameFeedStatus::Error) {
                break;
            }
            offset += std::min(chunk, length - offset);
        }
        api::Ping ping{};
        (void)api::decodePayload(std::span<const std::byte>{ input }.first(std::min<std::size_t>(length, 8U)),
                                 ping);
        api::Nack nack{};
        (void)api::decodePayload(
          std::span<const std::byte>{ input }.first(std::min<std::size_t>(length, 12U)), nack);
        const auto allocations{ ScopedAllocGuard::count() };
        EXPECT_EQ(0U, allocations);
    }
    EXPECT_GT(crcAcceptCount, 0U);
}

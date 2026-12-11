#pragma once

#include "svx/api/client/crc32c.hpp"
#include "svx/api/client/messages.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

// NOLINTBEGIN(readability-function-cognitive-complexity,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,readability-avoid-nested-conditional-operator,readability-identifier-naming)
// Normative mesh masks, widths, and IEEE-754 encodings are expressed at the wire boundary.
namespace svx::api::client
{
    enum class MeshValidationStatus : std::uint8_t
    {
        Ready,
        NeedMore,
        Invalid,
        Complete,
    };

    enum class MeshFinishStatus : std::uint8_t
    {
        Ok,
        ByteCountMismatch,
        CrcMismatch,
        InvalidState,
    };

    class MeshStreamValidator final
    {
      public:
        explicit MeshStreamValidator(const std::uint64_t declaredTotalBytes) noexcept
          : declaredTotalBytes_{ declaredTotalBytes }
        {
            if (declaredTotalBytes > MAX_MESH_DOWNLOAD_BYTES) {
                failed_ = true;
            }
        }

        [[nodiscard]] MeshValidationStatus feed(std::span<const std::byte> bytes) noexcept
        {
            if (failed_ || complete_) {
                return MeshValidationStatus::Invalid;
            }
            crc_.update(bytes);
            while (!bytes.empty()) {
                if (descriptorBytes_ < MeshDescriptor::WIRE_SIZE) {
                    const auto remaining{ MeshDescriptor::WIRE_SIZE - descriptorBytes_ };
                    const auto count{ bytes.size() < remaining ? bytes.size() : remaining };
                    for (std::size_t i{}; i < count; ++i) {
                        descriptorStorage_[descriptorBytes_ + i] = bytes[i];
                    }
                    bytes = bytes.subspan(count);
                    receivedBytes_ += count;
                    descriptorBytes_ += count;
                    if (descriptorBytes_ == MeshDescriptor::WIRE_SIZE && !acceptDescriptor()) {
                        return invalidate();
                    }
                    continue;
                }
                if (section_ == Section::Positions) {
                    if (!consumePositions(bytes)) {
                        return invalidate();
                    }
                }
                else if (section_ == Section::Indices) {
                    if (!consumeIndices(bytes)) {
                        return invalidate();
                    }
                }
                else if (section_ == Section::Deviation) {
                    if (!consumeDeviations(bytes)) {
                        return invalidate();
                    }
                }
                else {
                    return invalidate();
                }
            }
            if (receivedBytes_ == declaredTotalBytes_ && expectedComplete()) {
                return MeshValidationStatus::Ready;
            }
            return MeshValidationStatus::NeedMore;
        }

        [[nodiscard]] MeshFinishStatus finish(const std::uint32_t transferCrc32c) noexcept
        {
            return finish(declaredTotalBytes_, transferCrc32c);
        }

        // The two wire fields intentionally mirror the BulkEnd argument order.
        [[nodiscard]] MeshFinishStatus finish(
          const std::uint64_t expectedTotalBytes, // NOLINT(bugprone-easily-swappable-parameters)
          const std::uint32_t transferCrc32c) noexcept
        {
            if (failed_ || complete_) {
                return MeshFinishStatus::InvalidState;
            }
            if (receivedBytes_ != expectedTotalBytes || !expectedComplete()) {
                failed_ = true;
                return MeshFinishStatus::ByteCountMismatch;
            }
            if (crc_.finalize() != transferCrc32c) {
                failed_ = true;
                return MeshFinishStatus::CrcMismatch;
            }
            complete_ = true;
            return MeshFinishStatus::Ok;
        }

        [[nodiscard]] const MeshDescriptor& descriptor() const noexcept { return descriptor_; }
        [[nodiscard]] std::uint64_t expectedTotalBytes() const noexcept { return expectedTotalBytes_; }
        [[nodiscard]] std::uint64_t receivedBytes() const noexcept { return receivedBytes_; }

      private:
        enum class Section : std::uint8_t
        {
            Positions,
            Indices,
            Deviation,
            Done,
        };

        [[nodiscard]] bool acceptDescriptor() noexcept
        {
            if (!decodePayload(descriptorStorage_, descriptor_)) {
                return false;
            }
            const auto required{ 3U };
            if ((descriptor_.attributeMask & required) != required ||
                (descriptor_.attributeMask & ~7U) != 0U || descriptor_.vertexCount > MAX_MESH_VERTICES ||
                descriptor_.triangleCount > MAX_MESH_TRIANGLES) {
                return false;
            }
            for (std::size_t i{}; i < 3U; ++i) {
                if (!std::isfinite(descriptor_.bboxMinMm[i]) || !std::isfinite(descriptor_.bboxMaxMm[i]) ||
                    descriptor_.bboxMaxMm[i] < descriptor_.bboxMinMm[i]) {
                    return false;
                }
            }
            if (descriptor_.vertexCount == 0U &&
                (descriptor_.triangleCount != 0U || !detail::isExactPositiveZero(descriptor_.bboxMinMm[0]) ||
                 !detail::isExactPositiveZero(descriptor_.bboxMinMm[1]) ||
                 !detail::isExactPositiveZero(descriptor_.bboxMinMm[2]) ||
                 !detail::isExactPositiveZero(descriptor_.bboxMaxMm[0]) ||
                 !detail::isExactPositiveZero(descriptor_.bboxMaxMm[1]) ||
                 !detail::isExactPositiveZero(descriptor_.bboxMaxMm[2]))) {
                return false;
            }
            expectedTotalBytes_ = 48ULL + static_cast<std::uint64_t>(descriptor_.vertexCount) * 12ULL +
                                  static_cast<std::uint64_t>(descriptor_.triangleCount) * 12ULL +
                                  (((descriptor_.attributeMask & 4U) != 0U)
                                     ? static_cast<std::uint64_t>(descriptor_.vertexCount) * 4ULL
                                     : 0ULL);
            if (expectedTotalBytes_ != declaredTotalBytes_ || expectedTotalBytes_ > MAX_MESH_DOWNLOAD_BYTES) {
                return false;
            }
            expectedPositions_ = static_cast<std::uint64_t>(descriptor_.vertexCount) * 3ULL;
            expectedIndices_ = static_cast<std::uint64_t>(descriptor_.triangleCount) * 3ULL;
            expectedDeviations_ = ((descriptor_.attributeMask & 4U) != 0U)
                                    ? static_cast<std::uint64_t>(descriptor_.vertexCount)
                                    : 0ULL;
            section_ = expectedPositions_ != 0U    ? Section::Positions
                       : expectedIndices_ != 0U    ? Section::Indices
                       : expectedDeviations_ != 0U ? Section::Deviation
                                                   : Section::Done;
            return true;
        }

        [[nodiscard]] bool consumePositions(std::span<const std::byte>& bytes) noexcept
        {
            while (!bytes.empty() && section_ == Section::Positions) {
                while (partialSize_ < 4U && !bytes.empty()) {
                    partial_[partialSize_++] = bytes.front();
                    bytes = bytes.subspan(1U);
                    ++receivedBytes_;
                }
                if (partialSize_ == 4U) {
                    if (!std::isfinite(readF32LE(partial_))) {
                        return false;
                    }
                    partialSize_ = 0U;
                    ++sectionRecords_;
                    if (sectionRecords_ == expectedPositions_) {
                        advanceSection();
                    }
                }
            }
            return true;
        }

        [[nodiscard]] bool consumeIndices(std::span<const std::byte>& bytes) noexcept
        {
            while (!bytes.empty() && section_ == Section::Indices) {
                while (partialSize_ < 4U && !bytes.empty()) {
                    partial_[partialSize_++] = bytes.front();
                    bytes = bytes.subspan(1U);
                    ++receivedBytes_;
                }
                if (partialSize_ == 4U) {
                    if (readU32LE(partial_) >= descriptor_.vertexCount) {
                        return false;
                    }
                    partialSize_ = 0U;
                    ++sectionRecords_;
                    if (sectionRecords_ == expectedIndices_) {
                        advanceSection();
                    }
                }
            }
            return true;
        }

        [[nodiscard]] bool consumeDeviations(std::span<const std::byte>& bytes) noexcept
        {
            while (!bytes.empty() && section_ == Section::Deviation) {
                while (partialSize_ < 4U && !bytes.empty()) {
                    partial_[partialSize_++] = bytes.front();
                    bytes = bytes.subspan(1U);
                    ++receivedBytes_;
                }
                if (partialSize_ == 4U) {
                    const auto bits{ readU32LE(partial_) };
                    const auto exponent{ bits & 0x7F800000U };
                    const auto mantissa{ bits & 0x007FFFFFU };
                    if (exponent == 0x7F800000U && (mantissa == 0U || (mantissa & 0x00400000U) == 0U)) {
                        return false;
                    }
                    partialSize_ = 0U;
                    ++sectionRecords_;
                    if (sectionRecords_ == expectedDeviations_) {
                        advanceSection();
                    }
                }
            }
            return true;
        }

        constexpr void advanceSection() noexcept
        {
            sectionRecords_ = 0U;
            if (section_ == Section::Positions) {
                section_ = expectedIndices_ != 0U      ? Section::Indices
                           : expectedDeviations_ != 0U ? Section::Deviation
                                                       : Section::Done;
            }
            else if (section_ == Section::Indices) {
                section_ = expectedDeviations_ == 0U ? Section::Done : Section::Deviation;
            }
            else {
                section_ = Section::Done;
            }
        }

        [[nodiscard]] bool expectedComplete() const noexcept
        {
            return descriptorBytes_ == MeshDescriptor::WIRE_SIZE && section_ == Section::Done &&
                   partialSize_ == 0U;
        }
        [[nodiscard]] MeshValidationStatus invalidate() noexcept
        {
            failed_ = true;
            return MeshValidationStatus::Invalid;
        }

        std::uint64_t declaredTotalBytes_{};
        std::uint64_t expectedTotalBytes_{};
        std::uint64_t receivedBytes_{};
        std::uint64_t expectedPositions_{};
        std::uint64_t expectedIndices_{};
        std::uint64_t expectedDeviations_{};
        std::uint64_t sectionRecords_{};
        std::array<std::byte, MeshDescriptor::WIRE_SIZE> descriptorStorage_{};
        std::size_t descriptorBytes_{};
        std::array<std::byte, 4> partial_{};
        std::size_t partialSize_{};
        MeshDescriptor descriptor_{};
        Crc32c crc_{};
        Section section_{ Section::Positions };
        bool failed_{};
        bool complete_{};
    };
} // namespace svx::api::client
// NOLINTEND(readability-function-cognitive-complexity,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,readability-avoid-nested-conditional-operator,readability-identifier-naming)

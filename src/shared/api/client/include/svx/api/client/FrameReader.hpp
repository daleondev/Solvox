#pragma once

#include "svx/api/client/codec.hpp"

#include <array>
#include <cstddef>
#include <span>

// NOLINTBEGIN(readability-function-cognitive-complexity,modernize-use-designated-initializers,readability-identifier-naming)
// The reader is an intentionally compact finite-state machine over externally owned storage.
// For UnknownType with a valid header and CRC, the caller emits Nack(Unsupported)
// unless the incoming type is Nack, resets the reader, and keeps the session open (§10.1).
namespace svx::api::client
{
    enum class FrameFeedStatus : std::uint8_t
    {
        NeedMore,
        FrameReady,
        Error,
    };

    struct FrameView final
    {
        FrameHeader header{};
        std::span<const std::byte> payload{};
    };

    struct FeedResult final
    {
        FrameFeedStatus status{ FrameFeedStatus::NeedMore };
        DecodeError error{ DecodeError::None };
        std::size_t bytesConsumed{};
        FrameView frame{};
    };

    class FrameReader final
    {
      public:
        explicit constexpr FrameReader(const std::span<std::byte> payloadScratch) noexcept
          : payloadScratch_{ payloadScratch }
        {
        }

        [[nodiscard]] FeedResult feed(const std::span<const std::byte> chunk) noexcept
        {
            if (latchedError_ != DecodeError::None) {
                return { FrameFeedStatus::Error, latchedError_, 0U, {} };
            }
            FeedResult result{};
            std::size_t consumed{};
            while (consumed < chunk.size()) {
                if (headerBytes_ < HEADER_SIZE) {
                    const auto count{ (HEADER_SIZE - headerBytes_ < chunk.size() - consumed)
                                        ? HEADER_SIZE - headerBytes_
                                        : chunk.size() - consumed };
                    for (std::size_t i{}; i < count; ++i) {
                        headerBytesStorage_[headerBytes_ + i] = chunk[consumed + i];
                    }
                    headerBytes_ += count;
                    consumed += count;
                    if (headerBytes_ == HEADER_SIZE) {
                        if (!decodeHeader(headerBytesStorage_, header_)) {
                            return fail(DecodeError::InvalidPayload, consumed);
                        }
                        const auto error{ validateHeaderPreAlloc(header_, payloadScratch_.size()) };
                        if (error != DecodeError::None) {
                            return fail(error, consumed);
                        }
                        if (header_.payloadLen == 0U) {
                            return completeFrame(consumed);
                        }
                    }
                    continue;
                }

                const auto remaining{ static_cast<std::size_t>(header_.payloadLen) - payloadBytes_ };
                const auto count{ remaining < chunk.size() - consumed ? remaining : chunk.size() - consumed };
                for (std::size_t i{}; i < count; ++i) {
                    payloadScratch_[payloadBytes_ + i] = chunk[consumed + i];
                }
                payloadBytes_ += count;
                consumed += count;
                if (payloadBytes_ == header_.payloadLen) {
                    return completeFrame(consumed);
                }
            }
            result.bytesConsumed = consumed;
            return result;
        }

        constexpr void reset() noexcept
        {
            headerBytes_ = 0U;
            payloadBytes_ = 0U;
            header_ = {};
            latchedError_ = DecodeError::None;
        }

        [[nodiscard]] constexpr const FrameHeader& header() const noexcept { return header_; }

      private:
        [[nodiscard]] FeedResult completeFrame(const std::size_t consumed) noexcept
        {
            const auto payload{ payloadScratch_.first(header_.payloadLen) };
            if (crc32c(payload) != header_.crc32c) {
                return fail(DecodeError::CrcMismatch, consumed);
            }
            if (!isKnownMessageType(header_.msgType)) {
                return fail(DecodeError::UnknownType, consumed);
            }
            const FrameView view{ header_, payload };
            reset();
            return { FrameFeedStatus::FrameReady, DecodeError::None, consumed, view };
        }

        [[nodiscard]] FeedResult fail(const DecodeError error, const std::size_t consumed) noexcept
        {
            latchedError_ = error;
            return { FrameFeedStatus::Error, error, consumed, {} };
        }

        std::span<std::byte> payloadScratch_;
        std::array<std::byte, HEADER_SIZE> headerBytesStorage_{};
        FrameHeader header_{};
        std::size_t headerBytes_{};
        std::size_t payloadBytes_{};
        DecodeError latchedError_{ DecodeError::None };
    };
} // namespace svx::api::client
// NOLINTEND(readability-function-cognitive-complexity,modernize-use-designated-initializers,readability-identifier-naming)

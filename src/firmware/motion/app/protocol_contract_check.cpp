#include "app/protocol_contract_check.hpp"

#include "svx/firmware/protocol/protocol.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace svx::stm32::app
{
    namespace
    {
        namespace protocol = svx::firmware::protocol;

        [[nodiscard]] constexpr auto crcCheckVectorIsCorrect() noexcept -> bool
        {
            auto checkBytes{ std::array<std::uint8_t, protocol::CRC_CHECK_SIZE>{} };
            for (std::size_t index{ 0U }; index < checkBytes.size(); ++index) {
                checkBytes[index] = static_cast<std::uint8_t>(static_cast<std::uint8_t>('1') + index);
            }
            return protocol::crc16Ccitt(checkBytes) == protocol::CRC16_CHECK_VALUE;
        }

        static_assert(protocol::FRAME_MTU == protocol::EXPECTED_FRAME_MTU);
        static_assert(protocol::MotionReadyMsg::WIRE_SIZE == protocol::PAYLOAD_LENGTH_12);
        static_assert(sizeof(protocol::MotionReadyMsg) == protocol::PAYLOAD_LENGTH_12);
        static_assert(offsetof(protocol::MotionReadyMsg, commandSeq) == protocol::PAYLOAD_OFFSET_8);
        static_assert(offsetof(protocol::MotionReadyMsg, motionFlags) == protocol::PAYLOAD_OFFSET_10);
        static_assert(offsetof(protocol::MotionReadyMsg, reserved) == protocol::PAYLOAD_OFFSET_11);
        static_assert(std::is_trivially_copyable_v<protocol::SlaveStaging<4U>>);
        inline constexpr std::size_t SLAVE_STAGING_FRAME_SLOTS{ 8U };
        inline constexpr std::size_t SLAVE_STAGING_CONTROL_BYTES{ 128U };
        static_assert(sizeof(protocol::SlaveStaging<4U>) <=
                      ((protocol::FRAME_MTU * SLAVE_STAGING_FRAME_SLOTS) + SLAVE_STAGING_CONTROL_BYTES));
        static_assert(crcCheckVectorIsCorrect());
        inline constexpr bool PROTOCOL_CONTRACT_CHECK_PASSED{ true };
    } // namespace

    auto protocolContractCheck() noexcept -> bool { return PROTOCOL_CONTRACT_CHECK_PASSED; }
} // namespace svx::stm32::app

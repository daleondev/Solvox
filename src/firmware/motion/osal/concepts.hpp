#pragma once

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace svx::stm32::osal
{

    template<typename T>
    concept OsalScheduler = requires(T& scheduler, const T& constScheduler) {
        { scheduler.start() } noexcept -> std::same_as<void>;
        { constScheduler.tickCountMs() } noexcept -> std::same_as<std::uint32_t>;
    };

    template<typename T>
    concept OsalBundle = requires(T& bundle, const T& constBundle) {
        { bundle.scheduler() } noexcept;
        { constBundle.scheduler() } noexcept;
        requires std::is_lvalue_reference_v<decltype(bundle.scheduler())>;
        requires !std::is_const_v<std::remove_reference_t<decltype(bundle.scheduler())>>;
        requires OsalScheduler<std::remove_reference_t<decltype(bundle.scheduler())>>;
        requires std::is_lvalue_reference_v<decltype(constBundle.scheduler())>;
    };

} // namespace svx::stm32::osal

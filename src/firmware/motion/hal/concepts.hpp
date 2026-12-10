#pragma once

#include <concepts>
#include <type_traits>

namespace svx::stm32::hal
{

    template<typename T>
    concept SystemHal = requires(T& system) {
        { system.initSystem() } noexcept -> std::same_as<void>;
        { system.idleWait() } noexcept -> std::same_as<void>;
    };

    template<typename T>
    concept HalBundle = requires(T& bundle, const T& constBundle) {
        { bundle.system() } noexcept;
        { constBundle.system() } noexcept;
        requires std::is_lvalue_reference_v<decltype(bundle.system())>;
        requires !std::is_const_v<std::remove_reference_t<decltype(bundle.system())>>;
        requires SystemHal<std::remove_reference_t<decltype(bundle.system())>>;
        requires std::is_lvalue_reference_v<decltype(constBundle.system())>;
    };

} // namespace svx::stm32::hal

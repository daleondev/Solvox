#include "hal_factory.hpp"

namespace svx::stm32::hal
{
    DesktopHalBundle& HalFactory::create() noexcept
    {
        static constinit DesktopHalBundle bundle{};
        return bundle;
    }
} // namespace svx::stm32::hal

#include "hal_factory.hpp"

namespace svx::stm32::hal
{

    LinuxHalBundle& HalFactory::create() noexcept
    {
        static constinit LinuxHalBundle bundle{};
        return bundle;
    }

} // namespace svx::stm32::hal

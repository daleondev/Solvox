#include "hal_factory.hpp"

namespace svx::stm32::hal
{

    Stm32HalBundle& HalFactory::create() noexcept
    {
        static constinit Stm32HalBundle bundle{};
        return bundle;
    }

} // namespace svx::stm32::hal

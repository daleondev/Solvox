#include "osal_factory.hpp"

namespace svx::stm32::osal
{

    LinuxOsalBundle& OsalFactory::create() noexcept
    {
        static constinit LinuxOsalBundle bundle{};
        return bundle;
    }

} // namespace svx::stm32::osal

#include "osal_factory.hpp"

namespace svx::stm32::osal
{

    DesktopOsalBundle& OsalFactory::create() noexcept
    {
        static constinit DesktopOsalBundle bundle{};
        return bundle;
    }

} // namespace svx::stm32::osal

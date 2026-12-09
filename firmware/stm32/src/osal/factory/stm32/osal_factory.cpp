#include "osal_factory.hpp"

namespace svx::stm32::osal
{

    Stm32OsalBundle& OsalFactory::create() noexcept
    {
        static constinit Stm32OsalBundle bundle{};
        return bundle;
    }

} // namespace svx::stm32::osal

#include "app/version.hpp"

void svxCiWarningCheck() { const int unusedCiWarningCheck{ 0 }; }

static_assert(svx::stm32::app::firmwareVersion().major == 0U);
static_assert(svx::stm32::app::firmwareVersion().minor == 1U);
static_assert(svx::stm32::app::firmwareVersion().patch == 0U);

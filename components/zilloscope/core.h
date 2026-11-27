#pragma once
// Types of the core itself: the "effects" mode. Called by the ESPHome binding and the generated configurations
// before the project's own <component>_register functions.
#include "registry.h"

namespace zilloscope {

void zilloscope_register(Registry &registry);

}  // namespace zilloscope

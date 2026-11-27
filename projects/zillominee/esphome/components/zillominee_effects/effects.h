#pragma once
// Effects of the Zillominee (35 x 25), ported from its original firmware (display_effect.h): the "effects" mode
// shows them by name.
#include "../zilloscope/registry.h"

namespace zillominee {

// Adds the effect types below to the registry (called by the generated configuration).
void zillominee_effects_register(zilloscope::Registry &registry);

}  // namespace zillominee

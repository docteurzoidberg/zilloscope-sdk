#pragma once
// Screens of the Zillominee (35 x 25), first version (PLAN-ZILLOMINEE.md, step Z1): one plain screen per slot and
// the views of the clock and weather modes, in the 8-bit-hud font, so that the device and its simulator run. They
// are redrawn at step Z3.
#include "../zilloscope/registry.h"

namespace zillominee {

// Adds the screens and views below to the registry (called by the generated configuration).
void zillominee_screens_register(zilloscope::Registry &registry);

}  // namespace zillominee

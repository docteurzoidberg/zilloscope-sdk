#pragma once
// Screens of the Zillominee (35 x 25), redrawn at step Z3 of PLAN-ZILLOMINEE.md from Megazillo's (mock-ups of
// 2026-11-27): splash.h, waiting.h, ota_stream.h, offline.h, notification.h, and the views of the clock and weather
// modes (clock_view.h, the weather view below with weather_icons.h).
#include "../zilloscope/registry.h"

namespace zillominee {

// Adds the screens and views below to the registry (called by the generated configuration).
void zillominee_screens_register(zilloscope::Registry &registry);

}  // namespace zillominee

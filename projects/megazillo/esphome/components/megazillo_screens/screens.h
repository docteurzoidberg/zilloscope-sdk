#pragma once
// Screens of Megazillo (192 x 64), rewritten on the zilloscope core (step M2 of PLAN-SOCLE-COMMUN.md) from its own
// firmware: splash.h (the falling title), waiting.h (the radar), notification.h, ota_stream.h, offline.h, and the views
// of the clock and weather modes (clock_view.h, weather_view.h with weather_icons.h); their look in style.h.
#include "../zilloscope/registry.h"

namespace megazillo {

// Adds the screens and views above to the registry (called by the generated configuration).
void megazillo_screens_register(zilloscope::Registry &registry);

}  // namespace megazillo

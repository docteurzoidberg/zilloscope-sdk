#pragma once
// Mirrors only, when the device publishes nothing: a radio mast searching, a blinking red cross, OFFLINE, the time
// it was last seen (ctx.status, "SINCE 14:32"), the colour line unlit with a slow sweep.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class OfflineScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_offline" screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_offline_screen(zilloscope::Registry &registry);

}  // namespace megazillo

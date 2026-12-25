#pragma once
// The OTA screen: UPDATING over a bar that fills with the progress the core gives (a segment sweeping it while the
// progress is not known yet) and its percentage, then UPDATED or FAILED.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class OtaScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_ota" screen type to the registry (called by the generated configuration when the YAML uses it).
void register_ota_screen(zilloscope::Registry &registry);

}  // namespace megazillo

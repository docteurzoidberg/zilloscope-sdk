#pragma once
// The unavailable screen: an effect that cannot run (zilloscope/screen.h, Slot::UNAVAILABLE). A crossed circle, and under
// it "NO" and the missing sensors, or what is wrong with the effect's pack of assets and the file to put on the card; in
// amber, pulsing slowly.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class UnavailableScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_unavailable" screen type to the registry (called by the generated configuration when the YAML uses
// it).
void register_unavailable_screen(zilloscope::Registry &registry);

}  // namespace megazillo

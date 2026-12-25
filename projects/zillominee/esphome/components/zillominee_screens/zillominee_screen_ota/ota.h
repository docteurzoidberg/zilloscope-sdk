#pragma once
// The Zillominee's OTA screen, from the mock-up of 2026-11-27 (proposal A, chosen without the colour line and without
// options): OTA on top, a progress bar with a shine running along its fill, the percentage under it; OK in green once
// done, ERR in red on an error. Stateless: a function of the step's time, and of the progress and the status that the
// controller gives.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class OtaScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "zillominee_ota" screen type to the registry (called by the generated configuration when the YAML uses it).
void register_ota_screen(zilloscope::Registry &registry);

}  // namespace zillominee

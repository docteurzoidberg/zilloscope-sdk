#pragma once
// Waiting screen (the boot screen of Megazillo's own firmware), ported from the animation lab (BootAnim): radar scope
// with a phosphor sweep and moving contacts on the left, status terminal on the right (name, BOOT tag, status line,
// elapsed time, signal meter, bouncing comet), a tiny patrolling alien and the legacy multicolour line along the bottom
// edge. Loops while the controller waits (Wi-Fi, Home Assistant, the time).
#include <cstdint>

#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class WaitingScreen : public zilloscope::Screen {
 public:
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  // ctx.elapsed_ms: time since the screen started; ctx.status: the terminal's status line.
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;

 private:
  static constexpr int kScope = 63, kBlips = 6;
  uint8_t phos_[kScope * kScope]{};  // phosphor brightness of the scope
  uint8_t blip_a_[kBlips]{}, blip_r_[kBlips]{}, blip_v_[kBlips]{};
  float angle_{0}, decay_acc_{0}, wx_{176};
  int wdir_{-1};
};

// Adds the "megazillo_waiting" screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_waiting_screen(zilloscope::Registry &registry);

}  // namespace megazillo

#pragma once
// Boot screen, ported from the animation lab (BootAnim): radar scope with a phosphor sweep and moving contacts on the
// left, status terminal on the right (name, BOOT tag, status line, elapsed time, signal meter, bouncing comet), a tiny
// patrolling alien and the legacy multicolour line along the bottom edge. Loops until the controller leaves BOOT.
#include <cstdint>

#include "../megazillo_effects/kit.h"
#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"

namespace megazillo {

class BootScreen {
 public:
  void start(Canvas &canvas, Rng &rng);
  // now_ms: time since entering BOOT. status: the terminal's status line.
  void render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng, const char *status);

 private:
  static constexpr int kScope = 63, kBlips = 6;
  uint8_t phos_[kScope * kScope]{};  // phosphor brightness of the scope
  uint8_t blip_a_[kBlips]{}, blip_r_[kBlips]{}, blip_v_[kBlips]{};
  float angle_{0}, decay_acc_{0}, wx_{176};
  int wdir_{-1};
};

}  // namespace megazillo

#pragma once
// Splash screen, ported from the animation lab (SplashAnim), played once after boot (5.6 s): CRT power-on, the nine
// letters of MEGAZILLO stomping in with screen shake and dust, a ruler ground line, a cyan atomic wave throwing
// sparks through the title, the tagline typing out, a legacy colour bar and an ordered-dither dissolve.
#include <cstdint>
#include <vector>

#include "../megazillo_effects/kit.h"
#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"

namespace megazillo {

class SplashScreen {
 public:
  static constexpr uint32_t kDurationMs = 5600;

  void start(Canvas &canvas, Rng &rng);
  // now_ms: time since entering SPLASH. Returns false once the splash is over.
  bool render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng);

 private:
  void spawn_(float x, float y, float vx, float vy, float life_ms, uint8_t kind);

  static constexpr int kParticles = 128;
  std::vector<uint8_t> mask_;  // title letter index + 1 per pixel
  int16_t letter_y_[9]{};
  uint32_t landed_{0};
  float shake_{0};
  float px_[kParticles]{}, py_[kParticles]{}, vx_[kParticles]{}, vy_[kParticles]{};
  float life_[kParticles]{}, max_life_[kParticles]{};
  uint8_t kind_[kParticles]{};  // 0 = dust, 1 = spark
};

}  // namespace megazillo

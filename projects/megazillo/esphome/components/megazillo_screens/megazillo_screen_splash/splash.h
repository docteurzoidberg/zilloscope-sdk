#pragma once
// Splash screen, ported from the animation lab (SplashAnim), played whole at power-on (5.6 s): CRT power-on, the nine
// letters of MEGAZILLO stomping in with screen shake and dust, a ruler ground line, a cyan atomic wave throwing
// sparks through the title, the tagline typing out, a legacy colour bar and an ordered-dither dissolve.
#include <cstdint>
#include <vector>

#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class SplashScreen : public zilloscope::Screen {
 public:
  static constexpr uint32_t kDurationMs = 5600;

  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  // ctx.elapsed_ms: time since the splash started.
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
  uint32_t duration_ms() const override { return kDurationMs; }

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

// Adds the "megazillo_splash" screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_splash_screen(zilloscope::Registry &registry);

}  // namespace megazillo

#pragma once
// The Zillominee's splash: Megazillo's (splash_screen.cpp) shrunk to 35 x 25, as chosen by the user on the mock-up of
// 2026-11-27 (proposal D): a CRT power-on, ZILLO then MINEE stomping in letter by letter with dust and a shake, the
// ruler ground line, the cyan atomic wave and its sparks, the legacy colour bar and an ordered-dither dissolve, 5 s.
//
// Stateless: each frame is a function of the time since the splash started (dust and sparks are hashes thrown on
// fixed trajectories), so a mirror joining late draws the same frames.
#include <cstdint>
#include <vector>

#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class SplashScreen : public zilloscope::Screen {
 public:
  static constexpr uint32_t kDurationMs = 5000;

  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
  uint32_t duration_ms() const override { return kDurationMs; }

 private:
  std::vector<float> light_;   // the frame being drawn, RGB as floats (rounded once)
  std::vector<uint8_t> mask_;  // title letter index + 1 per pixel
};

// Adds the "zillominee_splash" screen type to the registry (called by the generated configuration when the YAML uses
// it).
void register_splash_screen(zilloscope::Registry &registry);

}  // namespace zillominee

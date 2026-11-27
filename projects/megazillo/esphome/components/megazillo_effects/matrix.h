#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// Glyph rain: 48 columns x 11 rows of 3x5 glyphs generated from the seed, each column with its own speed, trail
// fade and depth; white heads, green fading trails, glyphs mutating under the trail. Ported from the animation lab
// (MatrixAnim). Integer decay per column, ~3-5 k pixel writes per frame, no trig.
class MatrixEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "matrix"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  void respawn_(int c, zilloscope::Rng &rng, bool initial);

  static constexpr int kCols = 48, kRows = 11, kGlyphs = 48;
  uint16_t glyph_[kGlyphs]{};
  uint8_t cg_[kCols * kRows]{}, cb_[kCols * kRows]{};  // glyph index and brightness per cell
  float head_[kCols]{}, speed_[kCols]{}, rate_[kCols]{}, acc_[kCols]{};
  int16_t last_row_[kCols]{};
  uint8_t dim_[kCols]{};
};

// Adds the "matrix" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_matrix(zilloscope::Registry &registry);

}  // namespace megazillo

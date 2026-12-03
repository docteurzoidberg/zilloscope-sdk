#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"
#include "cycles.h"

namespace megazillo {

// Glyph rain: 48 columns x 11 rows of 3x5 glyphs generated from the seed, each column with its own speed, trail
// fade and depth; white heads, green fading trails, glyphs changing under the trail now and then. Ported from the
// animation lab (MatrixAnim). Each column falls once per period of its own, its speed, fade and depth drawn for that
// fall (cycles.h): a cell's brightness is the time since the head last passed it, so that a mirror joining late draws
// the same rain.
class MatrixEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "matrix"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  // One fall of a column: where its head starts (rows, above the top), its speed (rows/s), its fade (brightness
  // units/ms) and its depth.
  struct Fall {
    float head0, speed, rate;
    int dim;
  };
  Fall fall_(int c, uint32_t cycle) const;

  static constexpr int kCols = 48, kRows = 11, kGlyphs = 48;
  static constexpr uint32_t kGlyphChangeMs = 20000;  // a lit cell changes its glyph about this often
  uint16_t glyph_[kGlyphs]{};
  uint32_t seed_{0};
  uint32_t period_[kCols]{}, offset_[kCols]{};  // ms: each column falls once per period
};

// Adds the "matrix" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_matrix(zilloscope::Registry &registry);

}  // namespace megazillo

#pragma once
#include "../zilloscope/assets.h"
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"

namespace zilloscope_test {

// Small pictures repeated over the display, one after the other: a function of the time alone. Its pack of assets
// (mosaic.zsp, written by art/make_assets.py):
//   colors    u32 each, 0xRRGGBB
//   pictures  kSide x kSide bytes each, row by row: indices in the colours
// Without its bytes, or with others, nothing is drawn.
class MosaicEffect : public zilloscope::Effect {
 public:
  static constexpr int kSide = 8;
  static constexpr uint32_t kPeriod = 500;  // ms: a picture's time

  explicit MosaicEffect(const zilloscope::AssetPack &pack);
  const char *type() const override { return "mosaic"; }
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  const uint32_t *colors_;
  const uint8_t *pictures_;
  size_t color_count_, picture_count_;
};

// Adds the "mosaic" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_mosaic(zilloscope::Registry &registry);

}  // namespace zilloscope_test

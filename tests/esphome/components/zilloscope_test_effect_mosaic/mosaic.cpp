#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "mosaic.h"

#include <memory>

namespace zilloscope_test {

using namespace zilloscope;

MosaicEffect::MosaicEffect(const AssetPack &pack) {
  const AssetSection colors = pack.section("colors"), pictures = pack.section("pictures");
  colors_ = colors.array<uint32_t>();
  color_count_ = colors.count<uint32_t>();
  pictures_ = pictures.data;
  picture_count_ = pictures.size / (kSide * kSide);
}

void MosaicEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, Rng &rng) {
  canvas.clear();
  if (colors_ == nullptr || picture_count_ == 0)
    return;
  const uint8_t *picture = pictures_ + elapsed_ms / kPeriod % picture_count_ * (kSide * kSide);
  for (int y = 0; y < canvas.height(); y++)
    for (int x = 0; x < canvas.width(); x++) {
      const uint8_t cell = picture[y % kSide * kSide + x % kSide];
      const uint32_t color = cell < color_count_ ? colors_[cell] : 0;
      canvas.set(x, y, Rgb(uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color)));
    }
}

void register_mosaic(Registry &registry) {
  registry.effects().add("mosaic", [](const Params &, Registry &types) {
    return std::unique_ptr<Effect>(new MosaicEffect(types.assets().pack("mosaic")));
  });
}

}  // namespace zilloscope_test

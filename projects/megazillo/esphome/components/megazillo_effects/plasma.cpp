#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "plasma.h"

#include <cmath>

namespace megazillo {

using namespace zilloscope;

void PlasmaEffect::start(Canvas &canvas, Rng &rng) {
  for (int i = 0; i < 256; i++)
    sine_[i] = uint8_t(127.5f + 127.5f * fx::isin(i));  // the core's table, the same on every platform
}

void PlasmaEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) {
  const uint32_t t = now_ms / 16;
  for (int y = 0; y < canvas.height(); y++) {
    const uint8_t row = sine_[uint8_t(y * 4 + t)];
    for (int x = 0; x < canvas.width(); x++) {
      const uint8_t v = uint8_t(sine_[uint8_t(x * 3 + t * 2)] / 3 + sine_[uint8_t(x + y * 2 - t)] / 3 + row / 3);
      canvas.set(x, y, hsv(uint8_t(v + t), 230, 200));
    }
  }
}

void register_plasma(Registry &registry) {
  registry.effects().add("plasma", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new PlasmaEffect());
  });
}

}  // namespace megazillo

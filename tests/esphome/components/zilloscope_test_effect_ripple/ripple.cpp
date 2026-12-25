#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "ripple.h"

#include <cstdlib>

namespace zilloscope_test {

using namespace zilloscope;

void RippleEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, Rng &rng) {
  const int phase = fx::turn(pace_.at(elapsed_ms), kPeriod);
  for (int y = 0; y < canvas.height(); y++)
    for (int x = 0; x < canvas.width(); x++) {
      const int distance = std::abs(x - canvas.width() / 2) + std::abs(y - canvas.height() / 2);
      const int light = fx::isin8(distance * 16 - phase) + 127;  // 0..254
      canvas.set(x, y, Rgb(0, uint8_t(light / 2), uint8_t(light)));
    }
}

void register_ripple(Registry &registry) { registry.effects().add<RippleEffect>("ripple"); }

}  // namespace zilloscope_test

// The Zillominee's matrix (../matrix.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it, in each of its styles; and its origin style against the original (display_effect.h, DisplayMatrixEffect),
// copied below: the same frames for hours.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

#include "../matrix.h"
#include "stateless_effect.h"

namespace {

int failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    failures++;
    std::printf("FAIL %s\n", what.c_str());
  }
}

// The original matrix effect (display_effect.h, DisplayMatrixEffect), its noise() and colours line for line; its
// background, speed and line sizes are its defaults. Its hash's products wrap, as on the ESP32: written with unsigned
// products here, where a signed overflow would be undefined.
class OriginalMatrix {
 public:
  int rnd(int x, int y, int z) {
    int X = x ^ 1273419445;
    int Y = y ^ 897982756;
    int Z = z ^ 165135135;
    int tmp = int((unsigned(X) * 315132157u + unsigned(Y) * 1325782542u + unsigned(Z) * 315132189u) ^ 351356521u);
    if (tmp < 0)
      tmp = int(0u - unsigned(tmp));
    return tmp ^ (tmp >> 8) ^ int(unsigned(tmp) << 8);
  }

  int apow(int a, int b) { return 1000 + (a - 1000) * b / 1000; }

  int noise(int X, int Y, int T) {
    int n = background_;
    Y *= -1;
    for (int i = smallest_line_; i <= biggest_line_; i += line_iterator_) {
      if (i == 0)
        i = 1;
      int ny = 0;
      bool bkg = true;
      int y = Y + T * i / 1000;
      int x = X;
      int yi = y - (y % i);
      for (int y0 = yi; y0 <= yi + i * 2; y0 += i) {
        int yp = (rnd(x, y0, 0) % i) + y0;
        int random = rnd(x, y0, 1) & (64 | 2048 | 4096);
        if (random == 0 && yp >= y && yp - y < i) {
          ny = yp;
          bkg = false;
          break;
        }
      }
      if (!bkg)
        n = color_line(y, ny, i);
    }
    return n;
  }

  uint32_t color_line(int y, int ny, int size) {
    int dist = ny - y;
    int r = std::max(0, std::min(255, 200 * apow(2716, (dist - size) * 1000 / size) / 1000));
    int g = std::max(0, std::min(255, 255 * apow(2716, (dist - size) * 500 / size) / 1000));
    int b = std::max(0, std::min(255, 200 * apow(2716, (dist - size) * 1000 / size) / 1000));
    return (r << 16) + (g << 8) + b;
  }

  uint32_t background_{0x011902};
  uint8_t smallest_line_{8};
  uint8_t biggest_line_{32};
  uint8_t line_iterator_{8};
};

}  // namespace

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("matrix rain", 35 * 25, [] { return zillominee::MatrixEffect({}); });
  stateless("matrix glyphs", 35 * 3, [] { return zillominee::MatrixEffect({{"style", "glyphs"}}); });
  stateless("matrix origin", 35 * 25, [] { return zillominee::MatrixEffect({{"style", "origin"}}); });

  zilloscope::Rng rng;
  // matrix's origin style: the original's colour for every LED, its timer being millis() * 15 / 10.
  {
    zillominee::MatrixEffect matrix({{"style", "origin"}});
    OriginalMatrix original;
    zilloscope::Canvas ours(35, 25);
    int compared = 0, different = 0;
    auto compare = [&](uint64_t now_ms) {
      matrix.render(ours, now_ms, 33, rng);
      for (int y = 0; y < 25; y++)
        for (int x = 0; x < 35; x++) {
          const uint32_t c = original.noise(x, y, int(now_ms * 15 / 10));
          const uint8_t *p = ours.data() + (y * 35 + x) * 3;
          if (p[0] != (c >> 16 & 255) || p[1] != (c >> 8 & 255) || p[2] != (c & 255))
            different++;
        }
      compared++;
    };
    for (uint32_t step = 0; step < 30 * 60; step++)
      compare(step * 1000 / 30);
    for (uint32_t base : {3600000u, 36000000u})  // after an hour and ten hours (its int product held until ~12 h)
      for (uint32_t step = 0; step < 60; step++)
        compare(base + step * 33);
    check(different == 0, "matrix origin: the same LEDs as the original (" + std::to_string(different) +
                              " different, " + std::to_string(compared) + " frames)");
    std::printf("zillominee matrix origin: %d frames compared\n", compared);
  }
  return failures + stateless.failures() ? 1 : 0;
}

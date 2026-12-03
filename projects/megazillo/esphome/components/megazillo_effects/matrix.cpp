#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "matrix.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace megazillo {

using namespace zilloscope;

namespace {

// Brightness 0..255 to trail colour.
struct MatrixLut {
  uint8_t c[256 * 3];
  MatrixLut() {
    for (int v = 0; v < 256; v++) {
      const float k = v / 255.0f;
      c[v * 3] = uint8_t(k * k * k * 120);
      c[v * 3 + 1] = uint8_t(k * 235 + (k > 0 ? 20 : 0));
      c[v * 3 + 2] = uint8_t(k * k * 90);
    }
  }
};

const MatrixLut &lut() {
  static const MatrixLut l;
  return l;
}

}  // namespace

void MatrixEffect::start(Canvas &canvas, Rng &rng) {
  lut();
  for (int i = 0; i < kGlyphs; i++) {
    for (;;) {
      const uint32_t g = rng.next() & 0x7FFF;
      int n = 0;
      for (int b = 0; b < 15; b++)
        n += (g >> b) & 1;
      const uint32_t left = g & 0b100100100100100, right = g & 0b001001001001001;  // column 0 / 2 of each row
      if (n >= 6 && n <= 10 && left && right) {
        glyph_[i] = uint16_t(g);
        break;
      }
    }
  }
  seed_ = rng.next();
  for (int c = 0; c < kCols; c++) {
    period_[c] = 3000 + hash32(seed_, c, 1) % 5000;
    offset_[c] = hash32(seed_, c, 2) % period_[c];
  }
  fx::Fb(canvas).fill(0);
}

// The fall of column c in a cycle: it ends below the screen (row R + 6) within the column's period.
MatrixEffect::Fall MatrixEffect::fall_(int c, uint32_t cycle) const {
  Rng rng = rng_of(seed_, c, cycle);
  Fall f;
  f.head0 = float(-1 - fx::below(rng, 14));
  const float slowest = (kRows + 6 - f.head0) * 1000.0f / float(period_[c]);
  f.speed = fx::rangef(rng, std::max(4.0f, slowest), 15);
  f.rate = fx::rangef(rng, 0.21f, 0.73f);
  f.dim = 140 + fx::below(rng, 116);
  return f;
}

void MatrixEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t, Rng &) {
  const int C = kCols, R = kRows;
  fx::Fb fb(canvas);
  fb.fill(0);
  const uint8_t *table = lut().c;
  for (int c = 0; c < C; c++) {
    const CycleAt at = cycle_at(now_ms, period_[c], offset_[c]);
    const Fall now = fall_(c, at.index), before = fall_(c, at.index - 1);
    const float t = float(at.at);
    const int head = int(std::floor(now.head0 + now.speed * t / 1000));
    for (int r = 0; r < R; r++) {
      // When the head reached row r: in this fall, else in the one before.
      const float passed = (float(r) - now.head0) * 1000 / now.speed;
      const bool this_fall = t >= passed;
      const Fall &f = this_fall ? now : before;
      const float age = this_fall ? t - passed : t + float(period_[c]) - (float(r) - before.head0) * 1000 / before.speed;
      const int b = 255 - int(f.rate * age);
      if (b <= 0)
        continue;
      int cr, cgr, cbl;
      if (this_fall && head == r) {
        cr = 200, cgr = 255, cbl = 215;
      } else {
        const int j = b * 3;
        cr = (table[j] * f.dim) >> 8;
        cgr = (table[j + 1] * f.dim) >> 8;
        cbl = (table[j + 2] * f.dim) >> 8;
      }
      const uint32_t cell = uint32_t(r * C + c), fall = this_fall ? at.index : at.index - 1;
      const uint32_t change = uint32_t((uint64_t(now_ms) + hash32(seed_, cell, 3) % kGlyphChangeMs) / kGlyphChangeMs);
      const uint32_t g = glyph_[hash32(seed_, 100 + cell, fall, change) % kGlyphs];
      const int x0 = c * 4, y0 = r * 6;
      for (int bit = 0; bit < 15; bit++)
        if (g & (1u << (14 - bit)))
          fb.set(float(x0 + bit % 3), float(y0 + bit / 3), cr, cgr, cbl);
    }
  }
}

void register_matrix(Registry &registry) {
  registry.effects().add("matrix", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new MatrixEffect());
  });
}

}  // namespace megazillo

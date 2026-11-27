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
  std::memset(cb_, 0, sizeof(cb_));
  for (int c = 0; c < kCols; c++)
    respawn_(c, rng, true);
  for (float &a : acc_)
    a = 0;
  fx::Fb(canvas).fill(0);
}

void MatrixEffect::respawn_(int c, Rng &rng, bool initial) {
  head_[c] = initial ? fx::rangef(rng, -11, 11) : float(-1 - fx::below(rng, 14));
  speed_[c] = fx::rangef(rng, 4, 15);
  rate_[c] = fx::rangef(rng, 0.21f, 0.73f);  // brightness units per ms
  dim_[c] = uint8_t(140 + fx::below(rng, 116));
  last_row_[c] = int16_t(std::floor(head_[c]));
}

void MatrixEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) {
  const int C = kCols, R = kRows;
  for (int c = 0; c < C; c++) {
    acc_[c] += float(dt_ms) * rate_[c];
    int d = int(acc_[c]);
    acc_[c] -= float(d);
    if (d > 255)
      d = 255;
    if (d)
      for (int r = 0; r < R; r++) {
        const int v = cb_[r * C + c] - d;
        cb_[r * C + c] = uint8_t(v < 0 ? 0 : v);
      }
    head_[c] += speed_[c] * float(dt_ms) / 1000.0f;
    const int hr = int(std::floor(head_[c]));
    for (int r = last_row_[c] + 1; r <= hr; r++)
      if (r >= 0 && r < R) {
        cb_[r * C + c] = 255;
        cg_[r * C + c] = uint8_t(fx::below(rng, kGlyphs));
      }
    last_row_[c] = int16_t(hr);
    if (hr >= R + 6)
      respawn_(c, rng, false);
  }
  const int muts = std::min(8, int(float(dt_ms) * 0.014f + float(rng.next() & 255) / 256.0f));
  for (int k = 0; k < muts; k++) {
    const int i = fx::below(rng, C * R);
    if (cb_[i])
      cg_[i] = uint8_t(fx::below(rng, kGlyphs));
  }
  fx::Fb fb(canvas);
  fb.fill(0);
  const uint8_t *table = lut().c;
  for (int r = 0; r < R; r++)
    for (int c = 0; c < C; c++) {
      const int b = cb_[r * C + c];
      if (!b)
        continue;
      int cr, cgr, cbl;
      if (last_row_[c] == r) {
        cr = 200, cgr = 255, cbl = 215;
      } else {
        const int j = b * 3, dm = dim_[c];
        cr = (table[j] * dm) >> 8;
        cgr = (table[j + 1] * dm) >> 8;
        cbl = (table[j + 2] * dm) >> 8;
      }
      const uint32_t g = glyph_[cg_[r * C + c]];
      const int x0 = c * 4, y0 = r * 6;
      for (int bit = 0; bit < 15; bit++)
        if (g & (1u << (14 - bit)))
          fb.set(float(x0 + bit % 3), float(y0 + bit / 3), cr, cgr, cbl);
    }
}

void register_matrix(Registry &registry) {
  registry.effects().add("matrix", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new MatrixEffect());
  });
}

}  // namespace megazillo

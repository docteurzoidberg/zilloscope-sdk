#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "sunset.h"

#include <algorithm>
#include <cmath>

namespace megazillo {

using namespace zilloscope;

namespace {

constexpr int kHorizon = 38;

// Sun glow by squared distance (no sqrt at run time).
struct SunGlow {
  uint8_t v[26 * 26];
  SunGlow() {
    for (int d2 = 0; d2 < 676; d2++) {
      const float d = std::sqrt(float(d2)), k = 1 - (d - 18) / 8;
      v[d2] = uint8_t(d > 18 && d < 26 ? fx::round_js(70 * k * k) : 0);
    }
  }
};

const SunGlow &glow() {
  static const SunGlow g;
  return g;
}

}  // namespace

void SunsetEffect::start(Canvas &canvas, Rng &rng) {
  const int W = canvas.width(), H = canvas.height();
  glow();
  if (sky_.empty()) {
    sky_ = fx::gradient({{0, 6, 2, 24}, {0.5f, 44, 8, 74}, {0.85f, 96, 20, 96}, {1, 150, 40, 100}}, kHorizon);
    body_ = fx::gradient({{0, 255, 236, 110}, {0.5f, 255, 150, 60}, {1, 255, 50, 140}}, 36);
  }
  hf_.assign(W, 0);
  hn_.assign(W, 0);
  zt_.assign(H, 0);
  zb_.assign(H, 0);
  const int p1 = fx::below(rng, 256), p2 = fx::below(rng, 256);
  for (int x = 0; x < W; x++) {
    const float e = std::abs(x - 96) / 96.0f, e2 = std::max(0.0f, (std::abs(x - 96) - 34) / 62.0f);
    hf_[x] = uint8_t(kHorizon - std::max(0, fx::round_js(e * (10 + 3 * fx::isin(x * 4 + p1) + 2 * fx::isin(x * 9 + p2)))));
    hn_[x] = uint8_t(kHorizon -
                     std::max(0, fx::round_js(e2 * (7 + 2 * fx::isin(x * 6 + p2) + 1.5f * fx::isin(x * 13 + p1)))));
  }
  for (int y = kHorizon + 1; y < H; y++) {
    zt_[y] = 220.0f / float(y - kHorizon);
    zb_[y] = 220.0f / float(y - kHorizon + 1);
  }
  for (int i = 0; i < kStars; i++) {
    stars_[i * 3] = uint8_t(fx::below(rng, W));
    stars_[i * 3 + 1] = uint8_t(fx::below(rng, 18));
    stars_[i * 3 + 2] = uint8_t(fx::below(rng, 256));
  }
  fx::Fb(canvas).fill(0);
}

void SunsetEffect::render(Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, Rng &rng) {
  fx::Fb fb(canvas);
  const int W = fb.width(), H = fb.height();
  uint8_t *p = fb.data();
  const uint8_t *sun_glow = glow().v;
  const int HZ = kHorizon, CX = 96, CY = 27, R = 18;
  const int shift6 = int((now_ms / 200) % 6);  // stripe drift, only used modulo 6
  for (int y = 0; y < HZ; y++) {
    const float SR = sky_[y * 3], SG = sky_[y * 3 + 1], SB = sky_[y * 3 + 2];
    const int dy = y - CY, o = y - (CY - 3);
    const int gap_w = o >= 0 ? std::min(4, 1 + o / 5) : 0;
    const bool gap = o >= 0 && (((o - shift6) % 6 + 6) % 6) < gap_w;
    for (int x = 0; x < W; x++) {
      float r = SR, g = SG, b = SB;
      const int dx = x - CX;
      if (dx > -26 && dx < 26 && dy > -26) {
        const int d2 = dx * dx + dy * dy;
        if (d2 <= R * R + R && !gap) {
          const int k = (y - (CY - R)) * 3;
          r = body_[k];
          g = body_[k + 1];
          b = body_[k + 2];
        } else if (d2 < 676) {
          const float k = sun_glow[d2];
          r += k;
          g += k * 0.35f;
          b += k * 0.4f;
        }
      }
      uint8_t *q = p + (y * W + x) * 3;
      q[0] = uint8_t(r > 255 ? 255 : r);
      q[1] = uint8_t(g > 255 ? 255 : g);
      q[2] = uint8_t(b > 255 ? 255 : b);
    }
  }
  const int twinkle = int(fx::tmul(now_ms, 9, 100));
  for (int i = 0; i < kStars; i++) {
    const float v = 90 + 80 * fx::isin(stars_[i * 3 + 2] + twinkle);
    fb.add(stars_[i * 3], stars_[i * 3 + 1], int(v), int(v * 0.85f), int(v));
  }
  for (int x = 0; x < W; x++) {
    for (int y = hf_[x]; y < HZ; y++)
      fb.set(x, y, 40, 10, 64);
    if (hf_[x] < HZ)
      fb.set(x, hf_[x], 230, 80, 160);
    for (int y = hn_[x]; y < HZ; y++)
      fb.set(x, y, 16, 3, 30);
    if (hn_[x] < HZ)
      fb.set(x, hn_[x], 130, 36, 120);
  }
  for (int x = 0; x < W; x++)
    fb.set(x, HZ, 255, 130, 170);
  // Grid: (now * 0.03) % 3, exact for any uptime since 100 ms of travel is one line spacing.
  const float scroll = float(now_ms % 100) * 0.03f, F = 110, SPC = 1.5f;
  for (int y = HZ + 1; y < H; y++) {
    const float zt = zt_[y], zb = zb_[y], fade = std::min(1.0f, float(y - HZ) / 14.0f), f = 0.25f + 0.75f * fade;
    const float base = 6 + (y - HZ) * 0.5f;
    const bool hline = std::floor((zt + scroll) / 3) != std::floor((zb + scroll) / 3) || zt - zb > 4;
    const uint8_t lr = uint8_t(std::min(255.0f, base * 0.5f + 255 * f)), lg = uint8_t(50 * f),
                  lb = uint8_t(std::min(255.0f, base + 200 * f));
    uint8_t *row = p + y * W * 3;
    for (int x = 0; x < W; x++) {
      uint8_t *q = row + x * 3;
      if (hline) {
        q[0] = lr, q[1] = lg, q[2] = lb;
      } else {
        q[0] = uint8_t(base * 0.5f), q[1] = 0, q[2] = uint8_t(base);
      }
    }
    if (hline)
      continue;
    const float st = SPC * F / zt, sb = SPC * F / zb;  // line spacing in pixels at the row's top and bottom edge
    if (st < 2.2f) {
      const uint8_t r = uint8_t(base * 0.5f + 115 * f), g = uint8_t(22 * f), b = uint8_t(base + 90 * f);
      for (int x = 0; x < W; x++) {
        uint8_t *q = row + x * 3;
        q[0] = r, q[1] = g, q[2] = b;
      }
      continue;
    }
    const int kmax = int(std::ceil(97 / st));
    for (int k = -kmax; k <= kmax; k++) {  // each column line covers a short span on this row
      const float xa = CX + k * st, xb = CX + k * sb;
      int x0 = int(std::floor(std::min(xa, xb))), x1 = int(std::floor(std::max(xa, xb)));
      if (x0 < 0)
        x0 = 0;
      if (x1 > W - 1)
        x1 = W - 1;
      for (int x = x0; x <= x1; x++) {
        uint8_t *q = row + x * 3;
        q[0] = lr, q[1] = lg, q[2] = lb;
      }
    }
  }
}

void register_sunset(Registry &registry) {
  registry.effects().add("sunset", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new SunsetEffect());
  });
}

}  // namespace megazillo

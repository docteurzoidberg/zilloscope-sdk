#include "warp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace megazillo {

using namespace zilloscope;

namespace {

constexpr float kCruise = 0.18f, kJump = 2.2f;

float smoothstep(float u) { return u * u * (3 - 2 * u); }

// Depth speed (z/s) along the 14 s cycle: cruise 7 s, 1.8 s ramp up, 2 s hold, 1.8 s ramp down.
float speed_at(uint32_t now_ms) {
  const uint32_t c = now_ms % 14000;
  if (c < 7000)
    return kCruise;
  if (c < 8800)
    return kCruise + (kJump - kCruise) * smoothstep(float(c - 7000) / 1800.0f);
  if (c < 10800)
    return kJump;
  if (c < 12600)
    return kJump - (kJump - kCruise) * smoothstep(float(c - 10800) / 1800.0f);
  return kCruise;
}

}  // namespace

void WarpEffect::spawn_(int i, Rng &rng, float z) {
  float x, y;
  do {
    x = fx::rangef(rng, -2.4f, 2.4f);
    y = fx::rangef(rng, -0.8f, 0.8f);
  } while (std::fabs(x) < 0.06f && std::fabs(y) < 0.06f);
  x_[i] = x;
  y_[i] = y;
  z_[i] = z;
  t_[i] = uint8_t(fx::below(rng, 3));
}

void WarpEffect::start(Canvas &canvas, Rng &rng) {
  for (int i = 0; i < kStars; i++) {
    const float z = fx::rangef(rng, 0.05f, 1);  // drawn before the position, as the lab's argument
    spawn_(i, rng, z);
  }
  fx::Fb(canvas).fill(0);
}

void WarpEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) {
  fx::Fb fb(canvas);
  const int W = fb.width(), H = fb.height();
  const float sp = speed_at(now_ms), jump = (sp - kCruise) / (kJump - kCruise);
  fb.fill(0);
  if (jump > 0.05f) {
    const int b = int(14 * jump);
    uint8_t *p = fb.data();
    for (int i = 0; i < fb.size(); i += 3) {
      p[i + 1] = uint8_t(b >> 2);
      p[i + 2] = uint8_t(b);
    }
  }
  const float CX = 96, CY = 32, F = 40, s = float(dt_ms) / 1000.0f;
  for (int i = 0; i < kStars; i++) {
    z_[i] -= sp * s;
    if (z_[i] <= 0.02f) {
      spawn_(i, rng, 1);
      continue;
    }
    const float z = z_[i], hx = CX + x_[i] / z * F, hy = CY + y_[i] / z * F;
    if (hx < -1 || hx > W || hy < -1 || hy > H) {
      spawn_(i, rng, 1);
      continue;
    }
    float bri = (1.05f - z) * 255;
    if (bri > 255)
      bri = 255;
    const int tint = t_[i];
    const float r = tint == 2 ? bri : bri * 0.82f, g = bri * 0.9f, b = tint == 1 ? bri : bri * 0.85f;
    const float tz = std::min(1.0f, z + sp * 0.06f);
    if (tz - z > 0.004f) {
      const float tx = CX + x_[i] / tz * F, ty = CY + y_[i] / tz * F;
      fb.line(tx, ty, hx, hy, int(r * 0.5f), int(g * 0.5f), int(b * 0.55f), fx::Blend::ADD);
    }
    const int ri = int(r), gi = int(g), bi = int(b);
    fb.add(hx, hy, ri, gi, bi);
    if (z < 0.25f) {
      fb.add(hx + 1, hy, ri, gi, bi);
      fb.add(hx, hy + 1, ri, gi, bi);
      fb.add(hx + 1, hy + 1, ri, gi, bi);
    }
  }
  // HUD: corner brackets around the centre, warp factor and heading.
  static const int kCorners[4][4] = {{84, 24, 1, 1}, {108, 24, -1, 1}, {84, 40, 1, -1}, {108, 40, -1, -1}};
  for (const auto &c : kCorners)
    for (int k = 0; k < 4; k++) {
      fb.set(c[0] + c[2] * k, c[1], 140, 128, 70);
      fb.set(c[0], c[1] + c[3] * k, 140, 128, 70);
    }
  fb.set(96, 32, 200, 60, 40);
  const float wf = 1 + jump * 8;
  const int wi = int(wf), wd = int((wf - wi) * 10);
  char text[16];
  std::snprintf(text, sizeof(text), "WARP %d.%d", wi, wd);
  fb.text(2, 56, text, 255, 176, 48);
  std::snprintf(text, sizeof(text), "HDG 0%d", int(42 + (now_ms / 2000) % 3));
  fb.text(149, 56, text, 140, 128, 70);
}

void register_warp(Registry &registry) {
  registry.effects().add("warp", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new WarpEffect());
  });
}

}  // namespace megazillo

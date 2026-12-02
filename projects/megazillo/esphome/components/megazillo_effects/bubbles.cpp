#include "bubbles.h"

namespace megazillo {

using namespace zilloscope;

namespace {
constexpr int kVents[3] = {30, 101, 163};
}  // namespace

void BubblesEffect::spawn_(int i, Rng &rng, bool anywhere, int w, int h) {
  const int q = fx::below(rng, 100);
  const int r = q < 40 ? 0 : q < 68 ? 1 : q < 86 ? 2 : q < 95 ? 3 : 4;
  br_[i] = uint8_t(r);
  if (fx::below(rng, 3) == 0) {
    bx_[i] = float(fx::below(rng, w));
  } else {
    const int vent = kVents[fx::below(rng, 3)];
    bx_[i] = float(vent + fx::below(rng, 9) - 4);
  }
  by_[i] = float(anywhere ? fx::below(rng, h) : h + r + fx::below(rng, 14));
  bv_[i] = 6 + r * 3.5f + float(fx::below(rng, 5));
  bp_[i] = uint8_t(fx::below(rng, 256));
  bw_[i] = 0.5f + r * 0.38f;
}

void BubblesEffect::start(Canvas &canvas, Rng &rng) {
  const int w = canvas.width(), h = canvas.height();
  if (int(rows_.size()) != h * 3)
    rows_ = fx::gradient({{0, 24, 90, 140}, {0.35f, 8, 50, 100}, {1, 0, 10, 34}}, h);
  for (int i = 0; i < kBubbles; i++)
    spawn_(i, rng, true, w, h);
  for (int k = 0; k < kWeeds; k++) {
    wx_[k] = uint8_t(6 + k * 24 + fx::below(rng, 10));
    wh_[k] = uint8_t(8 + fx::below(rng, 16));
    wp_[k] = uint8_t(fx::below(rng, 256));
  }
  for (float &t : pop_t_)
    t = 0;
}

void BubblesEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) {
  fx::Fb fb(canvas);
  const int W = fb.width(), H = fb.height();
  uint8_t *p = fb.data();
  const int t1 = int(fx::tmul(now_ms, 2, 100) & 255), t2 = int(fx::tmul(now_ms, 13, 1000) & 255),
            t3 = int(fx::tmul(now_ms, 5, 100) & 255);
  for (int y = 0; y < H; y++) {
    const float R = rows_[y * 3], G = rows_[y * 3 + 1], B = rows_[y * 3 + 2];
    const float fall = y < 52 ? float(52 - y) / 52.0f * 40.0f : 0.0f;
    for (int x = 0; x < W; x++) {
      float r = R, g = G, b = B;
      if (fall > 0) {
        const float v = fx::isin(x * 2 + y + t1) + 0.6f * fx::isin(x * 3 - y * 2 - t2);
        if (v > 0.7f) {
          const float k = (v - 0.7f) * fall;
          r += k * 0.4f;
          g += k;
          b += k * 1.1f;
        }
      }
      if (y < 2) {
        const float s = fx::isin(x * 7 + t3 + y * 40);
        if (s > 0.7f) {
          const float k = (s - 0.7f) * 3;
          r += 60 * k;
          g += 90 * k;
          b += 110 * k;
        }
      }
      if (y >= 60) {
        const int n = ((x * 37 + y * 11) ^ (x >> 2)) & 7;
        r = float(60 + n * 3);
        g = float(52 + n * 3);
        b = float(36 + n * 2);
      }
      uint8_t *q = p + (y * W + x) * 3;
      q[0] = uint8_t(r > 255 ? 255 : r);
      q[1] = uint8_t(g > 255 ? 255 : g);
      q[2] = uint8_t(b > 255 ? 255 : b);
    }
  }
  // Seaweed.
  const int sway = int(fx::tmul(now_ms, 6, 100));
  for (int k = 0; k < kWeeds; k++) {
    const int h = wh_[k];
    for (int j = 0; j < h; j++) {
      const float off = fx::isin(wp_[k] + j * 10 - sway) * (float(j) / float(h)) * 3;
      const float x = wx_[k] + off, y = float(60 - j);
      fb.set(x, y, 30, 140, 70);
      if (j < h * 0.7f)
        fb.set(x + 1, y, 12, 80, 44);
    }
  }
  // Bubbles.
  const float s = float(dt_ms) / 1000.0f;
  const int wobble = int(fx::tmul(now_ms, 15, 100));
  for (int i = 0; i < kBubbles; i++) {
    const int r = br_[i];
    by_[i] -= bv_[i] * s;
    if (by_[i] - r <= 1) {
      for (int k = 0; k < kPops; k++)
        if (pop_t_[k] <= 0) {
          pop_x_[k] = bx_[i];
          pop_t_[k] = 180;
          break;
        }
      spawn_(i, rng, false, W, H);
      continue;
    }
    const float x = bx_[i] + fx::isin(bp_[i] + wobble) * bw_[i], y = by_[i];
    if (y - r > H)
      continue;
    if (r == 0) {
      fb.add(x, y, 70, 150, 200);
      continue;
    }
    if (r >= 2)
      fb.fill_circle(x, y, r - 1, 8, 18, 26, fx::Blend::ADD);
    fb.circle(x, y, r, 110, 200, 235, fx::Blend::MAX);
    const int d = (r >> 1) + (r > 2 ? 1 : 0);
    fb.add(x - d, y - d, 140, 150, 150);
  }
  for (int k = 0; k < kPops; k++) {
    if (pop_t_[k] <= 0)
      continue;
    pop_t_[k] -= float(dt_ms);
    const float kk = pop_t_[k] > 0 ? pop_t_[k] / 180.0f : 0.0f;
    const int v = int(200 * kk), x2 = v >> 1;
    const float x = pop_x_[k];
    fb.add(x, 1, v, v, v);
    fb.add(x - 1, 1, x2, x2, x2);
    fb.add(x + 1, 1, x2, x2, x2);
    fb.add(x, 0, x2, x2, x2);
    if (kk < 0.5f) {
      fb.add(x - 2, 0, v, v, v);
      fb.add(x + 2, 0, v, v, v);
    }
  }
}

void register_bubbles(Registry &registry) {
  registry.effects().add("bubbles", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new BubblesEffect());
  });
}

}  // namespace megazillo

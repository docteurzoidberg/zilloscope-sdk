// The fire effect algorithm is Liemmerle's; see fire.h.
#include "fire.h"

#include <algorithm>

namespace megazillo {

using namespace zilloscope;

void FireEffect::start(Canvas &canvas, Rng &rng) {
  const int w = canvas.width(), h = canvas.height();
  fw_ = w / block_;
  fh_ = h / block_;
  // Heat lost per simulated row (base + random bits & mask) and steps per second, per block size.
  if (block_ == 1) {
    mask_ = 7, base_ = 1, rate_ = 40;
  } else if (block_ == 2) {
    mask_ = 15, base_ = 2, rate_ = 24;
  } else {
    mask_ = 31, base_ = 4, rate_ = 15;
  }
  heat_.assign(size_t(fw_) * (fh_ + 1), 0);
  if (lut_.empty())
    lut_ = fx::gradient({{0, 0, 0, 0}, {0.12f, 0, 0, 0}, {0.3f, 120, 8, 0}, {0.5f, 220, 50, 0}, {0.68f, 255, 130, 0},
                         {0.84f, 255, 210, 40}, {1, 255, 255, 190}},
                        256);
  acc_ = 0;
  std::fill(el_, el_ + kSparks, 0.0f);
  fx::Fb fb(canvas);
  fb.fill(0);
  for (int i = 0; i < 60; i++)  // pre-heat so the first frame is lit
    step_(uint32_t(i) * 40, rng);
  draw_(fb);
}

void FireEffect::step_(uint32_t now, Rng &rng) {
  uint8_t *heat = heat_.data();
  // Seed row (index fh): integer sine sum + noise.
  const int p1 = int(now >> 4) & 255, p2 = int(now >> 3) & 255, row = fh_ * fw_;
  for (int x = 0; x < fw_; x++) {
    const int xs = x * block_;
    const int v = 168 + (fx::isin8(xs * 5 + p1) >> 1) + (fx::isin8(xs * 13 - p2) >> 2) + int(rng.next() & 31);
    heat[row + x] = uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
  }
  // Wind: drift table chosen from a slow integer sine.
  const int wind = fx::isin8(int(now >> 7));
  if (wind > 80) {
    drift_[0] = 0, drift_[1] = 1, drift_[2] = 1, drift_[3] = 0;
  } else if (wind < -80) {
    drift_[0] = 0, drift_[1] = -1, drift_[2] = -1, drift_[3] = 0;
  } else {
    drift_[0] = -1, drift_[1] = 0, drift_[2] = 1, drift_[3] = 0;
  }
  // Propagate upward (gather): every cell written once from the row below.
  uint32_t bits = 0;
  int left = 0;
  for (int y = 0; y < fh_; y++) {
    const int dst = y * fw_, src = (y + 1) * fw_;
    for (int x = 0; x < fw_; x++) {
      if (left == 0) {
        bits = rng.next();
        left = 4;
      }
      const int r = int(bits & 255);
      bits >>= 8;
      left--;
      int nx = x + drift_[r >> 6];
      if (nx < 0)
        nx += fw_;
      else if (nx >= fw_)
        nx -= fw_;
      const int v = ((heat[src + nx] + heat[src + x]) >> 1) - base_ - (r & mask_);
      heat[dst + x] = uint8_t(v < 0 ? 0 : v);
    }
  }
  // Sparks.
  const int width = fw_ * block_, height = fh_ * block_;
  const float s = 1.0f / float(rate_);
  for (int i = 0; i < kSparks; i++) {
    if (el_[i] <= 0) {
      if ((rng.next() & 63) < 3) {
        ex_[i] = float(rng.below(uint32_t(width)));
        ey_[i] = float(height - 4 - int(rng.below(10)));
        evx_[i] = float(wind >> 5) + fx::rangef(rng, -3, 3);
        evy_[i] = -fx::rangef(rng, 18, 34);
        el_[i] = fx::rangef(rng, 900, 2200);
      }
      continue;
    }
    ex_[i] += evx_[i] * s;
    ey_[i] += evy_[i] * s;
    el_[i] -= 1000 * s;
  }
}

void FireEffect::draw_(fx::Fb &fb) {
  const uint8_t *heat = heat_.data(), *lut = lut_.data();
  uint8_t *p = fb.data();
  const int w = fb.width();
  for (int cy = 0; cy < fh_; cy++)
    for (int cx = 0; cx < fw_; cx++) {
      const uint8_t *c = lut + heat[cy * fw_ + cx] * 3;
      for (int yy = 0; yy < block_; yy++) {
        uint8_t *q = p + ((cy * block_ + yy) * w + cx * block_) * 3;
        for (int xx = 0; xx < block_; xx++, q += 3) {
          q[0] = c[0];
          q[1] = c[1];
          q[2] = c[2];
        }
      }
    }
  for (int i = 0; i < kSparks; i++) {
    if (el_[i] <= 0)
      continue;
    const float k = std::min(1.0f, el_[i] / 900.0f);
    fb.add(ex_[i], ey_[i], int(255 * k), int(150 * k * k), int(40 * k * k));
  }
}

void FireEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) {
  const float period = 1000.0f / float(rate_);
  acc_ += float(dt_ms);
  if (acc_ > period * 4)
    acc_ = period * 4;
  bool stepped = false;
  while (acc_ >= period) {
    step_(now_ms, rng);
    acc_ -= period;
    stepped = true;
  }
  if (stepped) {
    fx::Fb fb(canvas);
    draw_(fb);
  }
}

void register_fire(Registry &registry) {
  registry.effects().add("fire", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new FireEffect(int(param_int(params, "block", 2))));
  });
}

}  // namespace megazillo

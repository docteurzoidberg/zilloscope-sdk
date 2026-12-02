#include "snow.h"

#include <cstring>

namespace megazillo {

using namespace zilloscope;

namespace {

struct SnowSprites {
  fx::Sprite deer_a, deer_b, sleigh;
  SnowSprites() {
    const std::initializer_list<fx::Key> deer = {{'a', 190, 160, 110}, {'b', 140, 85, 40}, {'d', 60, 30, 15},
                                                 {'k', 25, 14, 8},     {'w', 230, 225, 210}, {'g', 235, 185, 40}};
    deer_a = fx::make_sprite({"..........a..a", "..........aaa.", "..........bkbb", "..........bbbd", ".........bb...",
                              ".wbbbbbbbbb...", "..bggbbbbbbb..", "..bbbbbbbbbb..", "..b..b...b..b.", ".k...k..k....k"},
                             deer);
    deer_b = fx::make_sprite({"..........a..a", "..........aaa.", "..........bkbb", "..........bbbd", ".........bb...",
                              ".wbbbbbbbbb...", "..bggbbbbbbb..", "..bbbbbbbbbb..", "...bb....bb...", "....k.....k..."},
                             deer);
    sleigh = fx::make_sprite(
        {
            "..........w...........",
            ".........rr...........",
            "........rrr...........",
            "........wwww..........",
            "..nnn...sks...........",
            ".nnnnn..wwww..........",
            ".nnnnn.rrwwrr.......g.",
            "RRRRRRRRRRRRRRRRRR..g.",
            "RYYYYYYYYYYYYYYYYR..g.",
            ".RRRRRRRRRRRRRRRRR.g..",
            "...g.....g.....g..g...",
            "..gggggggggggggggg....",
        },
        {{'w', 240, 240, 240},
         {'r', 220, 30, 30},
         {'s', 240, 180, 140},
         {'k', 20, 10, 10},
         {'n', 150, 110, 60},
         {'R', 170, 20, 30},
         {'Y', 240, 190, 50},
         {'g', 200, 160, 60}});
  }
};

const SnowSprites &sprites() {
  static const SnowSprites s;
  return s;
}

}  // namespace

void SnowEffect::spawn_flake_(int i, Rng &rng, bool anywhere, int w, int h) {
  const int l = fx::below(rng, 10);
  fl_[i] = uint8_t(l < 4 ? 0 : l < 8 ? 1 : 2);
  fx_[i] = float(fx::below(rng, w));
  fy_[i] = float(anywhere ? fx::below(rng, h) : -1 - fx::below(rng, 8));
  fv_[i] = fl_[i] == 0 ? fx::rangef(rng, 5, 9) : fl_[i] == 1 ? fx::rangef(rng, 10, 16) : fx::rangef(rng, 18, 26);
  fp_[i] = uint8_t(fx::below(rng, 256));
}

void SnowEffect::start(Canvas &canvas, Rng &rng) {
  const int W = canvas.width(), H = canvas.height();
  sprites();
  bg_.assign(size_t(W) * H * 3, 0);
  fx::Fb bg(bg_.data(), W, H);
  const std::vector<uint8_t> night = fx::gradient({{0, 2, 4, 16}, {0.65f, 10, 18, 44}, {1, 16, 24, 54}}, H);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      std::memcpy(&bg_[(size_t(y) * W + x) * 3], &night[y * 3], 3);
  for (int i = 0; i < kStars; i++) {
    sx_[i] = uint8_t(fx::below(rng, W));
    sy_[i] = uint8_t(fx::below(rng, 34));
    sp_[i] = uint8_t(fx::below(rng, 256));
  }
  // Moon with glow.
  const int mx = 162, my = 12;
  for (int dy = -12; dy <= 12; dy++)
    for (int dx = -12; dx <= 12; dx++) {
      const int d2 = dx * dx + dy * dy;
      if (d2 <= 49) {
        bg.set(mx + dx, my + dy, 235, 232, 200);
      } else if (d2 < 144) {
        const float k = (float(144 - d2) / 95.0f) * 22.0f;
        bg.add(mx + dx, my + dy, int(k), int(k), int(k * 0.8f));
      }
    }
  bg.set(mx - 2, my - 2, 200, 196, 168);
  bg.set(mx - 3, my - 2, 200, 196, 168);
  bg.set(mx + 2, my + 1, 200, 196, 168);
  bg.set(mx - 1, my + 3, 205, 200, 172);
  bg.set(mx + 3, my - 3, 210, 206, 178);
  // Far hills with pines.
  for (int x = 0; x < W; x++) {
    const int hf = fx::round_js(44 + 4 * fx::isin(x * 2 + 30) + 3 * fx::isin(x * 5 + 100));
    for (int y = hf; y < H; y++)
      bg.set(x, y, 18, 26, 48);
    bg.set(x, hf, 44, 56, 86);
    if (fx::below(rng, 9) == 0) {
      const int th = 4 + fx::below(rng, 6);
      for (int j = 0; j < th; j++) {
        const int hw = int(j * 0.4f);
        for (int d = -hw; d <= hw; d++)
          bg.set(x + d, hf - th + j, 8, 18, 24);
      }
    }
  }
  // Near snowy ground.
  std::vector<uint8_t> gy(W);
  for (int x = 0; x < W; x++) {
    gy[x] = uint8_t(fx::round_js(54 + 2 * fx::isin(x * 3 + 10) + 1.5f * fx::isin(x * 7)));
    for (int y = gy[x]; y < H; y++) {
      const int k = (y - gy[x]) * 4 + fx::below(rng, 8);
      bg.set(x, y, 205 - k, 215 - k, 235 - (k >> 1));
    }
  }
  // Village houses {x, width, height}.
  static const int kHouses[5][3] = {{18, 11, 7}, {33, 9, 6}, {112, 12, 8}, {128, 9, 6}, {176, 10, 7}};
  for (const auto &house : kHouses) {
    const int hx = house[0], hw = house[1], hh = house[2];
    const int base = gy[hx + (hw >> 1)] + 1;
    bg.fill_rect(hx, base - hh, hw, hh, 52, 36, 46);
    const int roof_h = (hw >> 1) + 1;
    for (int j = 0; j < roof_h; j++) {
      const int ind = roof_h - 1 - j;
      for (int x = hx - 1 + ind; x <= hx + hw - ind; x++)
        bg.set(x, base - hh - roof_h + j, 215, 225, 242);
    }
    for (int wx = hx + 2; wx < hx + hw - 2; wx += 3)
      if (fx::below(rng, 3)) {
        bg.set(wx, base - hh + 2, 255, 190, 80);
        bg.set(wx, base - hh + 3, 230, 150, 50);
      }
    bg.fill_rect(hx + hw - 3, base - 3, 2, 3, 30, 18, 20);
  }
  for (int i = 0; i < kFlakes; i++)
    spawn_flake_(i, rng, true, W, H);
  for (float &t : tl_)
    t = 0;
  active_ = false;
  next_at_ = 2500;
  x_ = 0;
  base_y_ = 12;
  emit_acc_ = 0;
}

void SnowEffect::render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) {
  fx::Fb fb(canvas);
  const int W = fb.width(), H = fb.height();
  std::memcpy(fb.data(), bg_.data(), bg_.size());
  const float s = float(dt_ms) / 1000.0f;
  const int twinkle = int(fx::tmul(now_ms, 6, 100));
  for (int i = 0; i < kStars; i++) {
    const float v = 90 + 80 * fx::isin(sp_[i] + twinkle);
    if (v > 20)
      fb.max(sx_[i], sy_[i], int(v), int(v), int(v * 1.1f > 255 ? 255 : v * 1.1f));
  }
  // Sleigh.
  const SnowSprites &sp = sprites();
  if (!active_ && now_ms >= next_at_) {
    active_ = true;
    x_ = -96;
    base_y_ = 8 + fx::below(rng, 12);
  }
  if (active_) {
    x_ += 34 * s;
    const int bob = int(fx::tmul(now_ms, 25, 100));
    const float x = x_;
    const int sy = fx::round_js(base_y_ + fx::isin(bob - 40) * 1.2f);
    emit_acc_ += float(dt_ms);
    while (emit_acc_ > 25) {
      emit_acc_ -= 25;
      for (int i = 0; i < kTrail; i++)
        if (tl_[i] <= 0) {
          tx_[i] = x + 1 + float(fx::below(rng, 3));
          ty_[i] = float(sy + 8 + fx::below(rng, 3));
          tvx_[i] = fx::rangef(rng, -6, 4);
          tvy_[i] = fx::rangef(rng, 3, 10);
          tl_[i] = tm_[i] = fx::rangef(rng, 700, 1300);
          break;
        }
    }
    float px = x + 12, py = float(sy + 6);
    const uint32_t gallop = now_ms / 150;
    for (int k = 0; k < 4; k++) {
      const int rx = fx::round_js(x + 27 + k * 17);
      const int ry = fx::round_js(base_y_ + 2 + fx::isin(bob + k * 48) * 1.5f);
      fb.line(px, py, float(rx + 3), float(ry + 6), 170, 130, 50, fx::Blend::SET);
      fb.blit(((gallop + k) & 1) ? sp.deer_a : sp.deer_b, float(rx), float(ry));
      px = float(rx + 10);
      py = float(ry + 6);
    }
    fb.blit(sp.sleigh, x, float(sy));
    if (x > 200) {
      active_ = false;
      next_at_ = now_ms + 9000 + uint32_t(fx::below(rng, 9000));
    }
  }
  for (int i = 0; i < kTrail; i++) {
    if (tl_[i] <= 0)
      continue;
    tl_[i] -= float(dt_ms);
    tx_[i] += tvx_[i] * s;
    ty_[i] += tvy_[i] * s;
    const float k = tl_[i] > 0 ? tl_[i] / tm_[i] : 0.0f;
    if (rng.next() & 3)
      fb.add(tx_[i], ty_[i], int(255 * k), int(210 * k), int(90 * k));
  }
  // Snow.
  const float wind = fx::isin(int(now_ms / 500)) * 6 + 2;
  const int drift = int(fx::tmul(now_ms, 8, 100));
  for (int i = 0; i < kFlakes; i++) {
    const int l = fl_[i];
    const float f = l == 0 ? 0.4f : l == 1 ? 0.7f : 1.0f;
    fy_[i] += fv_[i] * s;
    fx_[i] += wind * f * s;
    if (fx_[i] < -2)
      fx_[i] += W + 4;
    else if (fx_[i] > W + 2)
      fx_[i] -= W + 4;
    if (fy_[i] > H + 1) {
      spawn_flake_(i, rng, false, W, H);
      continue;
    }
    const float x = fx_[i] + fx::isin(fp_[i] + drift) * 1.5f, y = fy_[i];
    if (l == 0) {
      fb.max(x, y, 110, 120, 140);
    } else if (l == 1) {
      fb.max(x, y, 185, 195, 215);
    } else {
      fb.set(x, y, 255, 255, 255);
      fb.max(x + 1, y, 170, 175, 190);
      fb.max(x, y + 1, 170, 175, 190);
      fb.max(x + 1, y + 1, 120, 125, 140);
    }
  }
}

void register_snow(Registry &registry) {
  registry.effects().add("snow", [](const Params &params, Registry &) {
    return std::unique_ptr<Effect>(new SnowEffect());
  });
}

}  // namespace megazillo

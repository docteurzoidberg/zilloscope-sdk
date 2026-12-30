#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "jukebox.h"

#include <algorithm>
#include <cmath>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/palette.h"

namespace zillominee {

using namespace zilloscope;
using fx::Colorf;
using fx::Frame;
using fx::hash32;
using fx::hsvf;
using fx::kParty;
using fx::sin_phase;
using fx::unit;

namespace {

constexpr int W = 35, H = 25, kX = 17, kY = 11;  // the display; the middle of the arch
constexpr int kRecordY = 9;
constexpr uint32_t kBeatMs = 495, kRecordMs = 1800;
constexpr Colorf kWhite{255, 255, 255}, kNone{0, 0, 0};
constexpr const char *kNote[] = {".nn", ".n.", ".n.", "nn.", "nn."};

}  // namespace

void JukeboxEffect::start(Canvas &, Rng &rng) {
  seed_ = rng.next();
  body_.clear();
  for (int y = 0; y < H; y++)
    for (int x = 4; x <= 30; x++) {
      const float side = std::fabs(float(x - kX)), up = float(kY - y);
      const float d = y < kY ? fx::length(side, up) : side;
      if (d > 11.5f)
        continue;
      Cell cell{uint8_t(x), uint8_t(y), GRILLE, 0};
      // Along the arch in pixels, from its top: a quarter of a turn, then straight down.
      cell.along = (y < kY ? fx::angle_of(up, side) * (11 / fx::kUnits) : 17.3f - up) / 40;
      cell.part = d > 10.6f ? NEON : d > 9.5f ? NEON_INNER : d > 8.4f ? WOOD : d > 6.6f ? TUBE
                  : y < 14 ? WINDOW : y == 14 ? SHELF : y == 15 ? SHELF_EDGE : GRILLE;
      body_.push_back(cell);
    }
  record_.clear();
  for (int y = -4; y <= 4; y++)
    for (int x = -5; x <= 5; x++) {
      const float d = fx::sqrt(float(x * x) + float(y * y) * 1.35f);
      if (d <= 5.1f)
        record_.push_back({int8_t(kX + x), int8_t(kRecordY + y), fx::angle_of(float(x), float(y)), d});
    }
}

void JukeboxEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const uint32_t beat = uint32_t(now / kBeatMs);
  const float kick = fx::decay(float(uint32_t(now % kBeatMs)) * (3.0f / kBeatMs));
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  f.fill(Colorf{10, 4, 26}, Colorf{26, 8, 34});
  f.glow(kX, 12, 19, hsvf(float(uint32_t(now % 9000)) / 9000, 0.8f, 1), 0.16f + 0.1f * kick);

  const float run = float(uint32_t(now % 5000)) / 5000, warm = 0.08f + 0.06f * sin_phase(now, 4000);
  for (const Cell &cell : body_) {
    Colorf c;
    switch (cell.part) {
      case NEON: c = hsvf(cell.along - run, 0.85f, 1); break;
      case NEON_INNER: c = mix(hsvf(cell.along - run, 0.85f, 1), kWhite, 0.25f); break;
      case WOOD: c = {120, 62, 26}; break;
      case TUBE: c = mix(kNone, hsvf(warm - cell.along * 0.12f, 0.9f, 1), 0.65f + 0.25f * kick); break;
      case WINDOW: c = mix(Colorf{20, 10, 40}, Colorf{70, 30, 80}, float(cell.y) / 14); break;
      case SHELF: c = {225, 225, 240}; break;
      case SHELF_EDGE: c = {130, 130, 155}; break;
      default: c = {30, 12, 18}; break;
    }
    f.put(cell.x, cell.y, c);
  }
  for (uint32_t i = 0; i < 12; i++) {  // the bubbles of the tubes
    const uint32_t period = 2200 + i * 130;
    const auto k = fx::cycle_at(now, period, hash32(seed_, i, 1) % period);
    f.splat(kX + (i % 2 ? 7.5f : -7.5f), H - float(k.at) / float(period) * (H - kY), Colorf{255, 255, 235}, 0.8f);
  }

  const float turned = float(uint32_t(now % kRecordMs)) * (256.0f / kRecordMs);
  for (const Groove &g : record_) {
    const float side = fx::wave(g.angle - turned), side2 = side * side, side4 = side2 * side2;
    f.put(g.x, g.y, g.distance < 1     ? Colorf{255, 240, 200}
                    : g.distance < 2.3f ? (side > 0 ? Colorf{255, 60, 80} : Colorf{255, 170, 40})
                                        : mix(Colorf{14, 12, 20}, Colorf{120, 120, 160}, side4 * side4));
  }
  static constexpr int8_t kArm[4][2] = {{22, 5}, {22, 6}, {21, 7}, {20, 8}};
  for (const auto &at : kArm)
    f.put(at[0], at[1], Colorf{235, 235, 250});

  for (uint32_t i = 0; i < 6; i++) {  // the grille
    const float level = kick * (0.55f + 0.45f * unit(seed_, i, beat)) + 0.2f * unit(seed_, i, uint32_t(now / 165), 1);
    const int lit = 1 + fx::round_js(6 * std::min(1.0f, level));
    for (int s = 0; s < 8; s++)
      f.put(kX - 5 + int(i) * 2, H - 1 - s, s < lit ? mix(Colorf{255, 200, 60}, Colorf{255, 50, 90}, float(s) / 7) : Colorf{66, 34, 30});
  }
  for (uint32_t i = 0; i < 4; i++) {  // the notes that fly away
    const auto k = fx::cycle_at(now, 3600, i * 900);
    const float u = float(k.at) / 3600, a = std::min(1.0f, 3 - 3 * u);
    const int x = fx::round_js((i % 2 ? 30 + u * 3 : 1 - u * 1.5f) + 1.2f * sin_phase(k.at, 1500)), y = fx::round_js(19 - u * 22);
    for (int j = 0; j < 5; j++)
      for (int n = 0; n < 3; n++)
        if (kNote[j][n] != '.')
          f.mix(float(x + n), float(y + j), kParty[(i + k.index) % 6], a);
  }
  f.out(canvas);
}

void register_jukebox(Registry &registry) { registry.effects().add<JukeboxEffect>("jukebox"); }

}  // namespace zillominee

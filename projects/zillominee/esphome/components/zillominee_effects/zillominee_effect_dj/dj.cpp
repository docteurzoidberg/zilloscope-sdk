#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "dj.h"

#include <algorithm>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/palette.h"
#include "../zilloscope_fx/pen.h"
#include "../zilloscope_gfx/drawing.h"

namespace zillominee {

using namespace zilloscope;
using fx::Colorf;
using fx::decay;
using fx::Frame;
using fx::hash32;
using fx::kParty;
using fx::sin_phase;
using fx::unit;
using fx::wave;

namespace {

constexpr int W = 35, H = 25;
constexpr uint32_t kBeatMs = 495;  // about 121 beats a minute
constexpr Colorf kSleeve{70, 90, 230}, kHand{255, 190, 145}, kCrowd{58, 30, 88}, kCrowdHand{175, 110, 120};

// c cap, g headphones, s skin, k eye, t hoodie
constexpr const char *kDj[] = {"..cccc.", ".cccccc", "gssssg.", "gskskg.", ".ssss..",
                               "..ss...", ".tttt..", "tttttt.", "tttttt.", "tttttt."};
constexpr Ink kDjInks[] = {{'c', Rgb(225, 40, 70)}, {'g', Rgb(240, 240, 255)}, {'s', Rgb(235, 170, 125)},
                           {'k', Rgb(30, 15, 25)}, {'t', Rgb(70, 90, 230)}};
DRAWING_CHECK(kDj, kDjInks);
constexpr Inks kDjColors = make_inks(kDjInks);

void spot(Frame &f, int x, int y, const Colorf &c) { f.set(float(x), float(y), c); }

// Twelve bars of seven segments: the kick on the left, the hats between the beats on the right, some wandering.
void equaliser(Frame &f, uint32_t seed, uint64_t now, float into, float kick) {
  const uint32_t quarter = uint32_t(now * 4 / kBeatMs);
  const float part = float(uint32_t(now * 4 % kBeatMs)) / kBeatMs, hat = decay((into < 0.5f ? into + 0.5f : into - 0.5f) * 4);
  for (int i = 0; i < 12; i++) {
    const float right = float(i) / 11;
    const float wander = fx::lerp(unit(seed, uint32_t(i), quarter), unit(seed, uint32_t(i), quarter + 1), part);
    const float level = std::min(1.0f, 0.08f + 0.62f * ((1 - right) * kick + right * hat) + 0.62f * wander * wander);
    const int lit = fx::round_js(level * 7);
    for (int s = 0; s < 7; s++) {
      const Colorf c = s > 5 ? Colorf{255, 40, 70} : s > 3 ? Colorf{255, 170, 30} : Colorf{40, 220, 150};
      for (int x = i * 3; x < i * 3 + 2; x++)
        f.mix(float(x), float(14 - s * 2), s < lit ? c : Colorf{22, 14, 40}, s < lit ? 0.85f : 1.0f);
    }
  }
}

// A deck: a record seen at a slant, two marks that turn, its label.
void deck(Frame &f, int cx, uint64_t now) {
  static constexpr int kHalf[4] = {2, 4, 4, 2};
  for (int y = 0; y < 4; y++)
    for (int x = -kHalf[y]; x <= kHalf[y]; x++)
      spot(f, cx + x, 12 + y, x == -kHalf[y] || x == kHalf[y] ? Colorf{165, 170, 205} : Colorf{22, 20, 34});
  const float a = float(fx::turn(now, 1100) + cx);
  for (float half_turn : {0.0f, 128.0f})
    f.set(float(cx) + 2.6f * wave(a + half_turn), 13.5f + 1.2f * fx::cowave(a + half_turn), Colorf{150, 155, 200});
  for (int x = -1; x <= 1; x++)
    for (int y : {13, 14})
      spot(f, cx + x, y, Colorf{255, 80, 110});
}

// The crowd: heads and shoulders that jump in turn, some hands in the air, all of them when `up`.
void crowd(Frame &f, uint32_t seed, uint32_t beat, float kick, bool up) {
  for (int i = 0; i < 9; i++) {
    const float jump = ((beat + uint32_t(i)) % 2 == 0 ? kick * 1.6f : 0) + (up ? 1.0f : 0.0f);
    const int x = i * 4 + i % 2, y = fx::round_js(23 - jump);
    spot(f, x, y, kCrowd);
    spot(f, x + 1, y, kCrowd);
    for (int k = y + 1; k < H; k++)
      for (int d = -1; d < 3; d++)
        spot(f, x + d, k, kCrowd);
    if (!up && hash32(seed, uint32_t(i), beat >> 3) % 2 == 0)
      continue;
    spot(f, x + 2, y - 1, kCrowd);
    spot(f, x + 2, y - 2, kCrowdHand);
    if (up)
      spot(f, x - 1, y - 1, kCrowdHand);
  }
}

}  // namespace

void DjEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void DjEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const uint32_t beat = uint32_t(now / kBeatMs), bar = beat >> 3;
  const float into = float(uint32_t(now % kBeatMs)) / kBeatMs, kick = decay(into * 4);
  const bool up = bar % 2 == 1;
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  f.fill(Colorf{6, 2, 16}, Colorf{18, 4, 30});
  equaliser(f, seed_, now, into, kick);
  for (int b = 0; b < 2; b++)
    f.beam({0, 15, b ? 34.0f : 0.0f, 17 + (b ? 9.0f : -9.0f) * sin_phase(now + uint32_t(b) * 800, 3960), 0.3f, 2.6f, 0.4f, 0.15f},
           kParty[(bar + uint32_t(b) * 3) % 6]);

  // The DJ nods on the beat; a dark edge parts them from the wall.
  const int x0 = 14, y0 = into < 0.35f ? 5 : 4;
  for (int y = -1; y < 11; y++)
    for (int x = -1; x < 8; x++)
      f.mix(float(x0 + x), float(y0 + y), Colorf{5, 2, 14}, 0.75f);
  f.draw(drawing(kDj), kDjColors, float(x0), float(y0));
  // The left hand scratches; the right one too, or it points up.
  const int scratch = fx::round_js(sin_phase(now, kBeatMs) * 1.4f);
  spot(f, 13, y0 + 8, kSleeve);
  spot(f, 12, y0 + 9, kSleeve);
  spot(f, 11, y0 + 10, kSleeve);
  if (up) {
    const int sway = into < 0.5f ? 0 : 1;
    spot(f, 20, y0 + 6, kSleeve);
    spot(f, 21, y0 + 5, kSleeve);
    spot(f, 22, y0 + 4, kSleeve);
    spot(f, 22, y0 + 3, kSleeve);
    spot(f, 22 + sway, y0 + 2, kHand);
    spot(f, 22 + sway, y0 + 1, kHand);
  } else {
    spot(f, 20, y0 + 8, kSleeve);
    spot(f, 21, y0 + 9, kSleeve);
  }

  for (int y = 15; y < 21; y++)  // the booth
    for (int x = 3; x < 32; x++)
      spot(f, x, y, y == 15 ? Colorf{150, 155, 190} : Colorf{24, 20, 44});
  deck(f, 7, now);
  deck(f, 27, now);
  for (int hand = 0; hand < (up ? 1 : 2); hand++)
    for (int x = 0; x < 2; x++)
      spot(f, (hand ? 25 - scratch : 9 + scratch) + x, 13, kHand);
  crowd(f, seed_, beat, kick, up);
  f.out(canvas);

  // Its name on the booth, a letter brighter in turn: pixel art, straight on the canvas, over the hands of the crowd.
  fx::Pen<W, H> pen(canvas.data());
  const uint32_t on = uint32_t(now * 2 / kBeatMs) % 5;
  for (uint32_t i = 0; i < 5; i++) {
    const char letter[2] = {"ZILLO"[i], 0};
    pen.text(letter, 8 + int(i) * 4, 16, fx::rounded(mix(kParty[(i + bar) % 6], Colorf{255, 255, 255}, i == on ? 0.6f : 0)));
  }
}

void register_dj(Registry &registry) { registry.effects().add<DjEffect>("dj"); }

}  // namespace zillominee

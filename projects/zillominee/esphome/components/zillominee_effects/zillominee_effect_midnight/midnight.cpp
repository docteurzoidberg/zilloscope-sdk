#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "midnight.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/fx.h"
#include "midnight_art.h"

namespace zillominee {

using namespace zilloscope;
using fx::clamp01;
using fx::Colorf;
using fx::cowave;
using fx::cycle_at;
using fx::decay;
using fx::ease;
using fx::Frame;
using fx::hash32;
using fx::rangef;
using fx::rng_of;
using fx::scaled;
using fx::sin_phase;
using fx::unit;
using fx::wave;

namespace {

constexpr int W = 35, H = 25;
constexpr uint32_t kFinaleMs = 24000, kCelebrationMs = 32000;
constexpr Colorf kWhite{255, 255, 255}, kGold{255, 190, 60}, kOrange{255, 130, 25}, kRed{255, 45, 40};
constexpr Colorf kParty[6] = {{255, 60, 90}, {255, 170, 30}, {255, 230, 80}, {60, 220, 120}, {50, 170, 255}, {190, 90, 255}};

void sky(Frame &f, const Colorf &top, const Colorf &bottom) {
  for (int y = 0; y < H; y++) {
    const Colorf c = mix(top, bottom, float(y) / H);
    for (int x = 0; x < W; x++)
      f.put(x, y, c);
  }
}

// A darker rectangle behind a text.
void shade(Frame &f, int x, int y, int w, int h, float a) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++)
      f.mix(float(i), float(j), Colorf{0, 0, 6}, a);
}

void text(Frame &f, int x, int y, const char *str, int sx, int sy, const Colorf &c) {
  fx::text_pixels(float(x), float(y), str, sx, sy, [&](int px, int py) { f.set(float(px), float(py), c); });
}

// ---- the fireworks ----

constexpr uint32_t kRiseMs = 850, kBurstMs = 1900;
enum Kind { PEONY, RING, TWO_RINGS, WILLOW, GLITTER, KINDS };

// One shell, `at` ms after it left the ground: it rises, then opens.
void shell(Frame &f, uint32_t seed, uint32_t number, uint32_t at) {
  if (at >= kRiseMs + kBurstMs)
    return;
  Rng r = rng_of(seed, number, 11);
  const float x = float(r.range(6, W - 7));
  const float top = float(r.range(5, 10));
  const int kind = int(r.below(KINDS));
  const int hue = int(r.below(6));
  const float reach = float(r.range(7, 10));
  const float lean = rangef(r, -3, 3);
  const int second = (hue + r.range(1, 3)) % 6;
  if (at < kRiseMs) {
    for (int k = 0; k < 5; k++) {
      const float u = clamp01((float(at) - float(k * 45)) / kRiseMs), e = 1 - (1 - u) * (1 - u);
      f.splat(x + lean * (1 - e), H + (top - H) * e, Colorf{255, 200, 130}, k ? 0.35f * (1 - float(k) * 0.2f) : 0.9f);
    }
    return;
  }
  const uint32_t age = at - kRiseMs;
  const float seconds = float(age) / 1000, life = clamp01(1.25f * (1 - float(age) / kBurstMs));
  const bool willow = kind == WILLOW;
  const Colorf young = willow ? Colorf{255, 200, 90} : kParty[hue], old = willow ? Colorf{255, 110, 10} : kParty[second];
  const Colorf color = mix(old, young, life);
  f.glow(x, top, 5, kWhite, 0.9f * decay(float(age) / 90));
  // How far the sparks and their trails have come: the same for all of them.
  const int trail = willow ? 6 : 3;
  float way[7], fall[7], light[7];
  for (int k = 0; k <= trail; k++) {
    const float t = std::max(0.0f, seconds - float(k) * (willow ? 0.095f : 0.055f));
    way[k] = reach * (1 - decay(3.4f * t));
    fall[k] = (willow ? 3.6f : 1.8f) * t * t;
    light[k] = life * (k ? 0.6f * (1 - float(k) * 0.125f) : 1.7f);
  }
  const int count = kind == RING ? 14 : willow ? 12 : 18;
  for (int i = 0; i < count; i++) {
    const uint32_t hash = hash32(seed, number, uint32_t(i));
    const float a = float(i * 256 / count + int(hash & 7));
    const float far = kind == RING ? 1.0f : kind == TWO_RINGS ? (i % 2 ? 1.0f : 0.5f) : 0.75f + 0.25f * fx::unit_of(hash);
    const float dx = wave(a) * far, dy = cowave(a) * far;
    const float glitter = kind == GLITTER && age > 700 ? float(hash32(seed, uint32_t(i), age / 66) & 1) * 1.6f : 1.0f;
    if (glitter == 0)
      continue;
    for (int k = trail; k >= 0; k--)
      f.splat(x + dx * way[k], top + dy * way[k] + fall[k], color, light[k] * glitter);
  }
}

// A sky of shells: `slots` launchers, each on a period of its own.
void shells(Frame &f, uint32_t seed, uint64_t now, int slots) {
  for (int s = 0; s < slots; s++) {
    const auto c = cycle_at(now, uint32_t(2800 + s * 230), uint32_t(s * 1090));
    shell(f, seed + uint32_t(s) * 977, c.index, c.at);
  }
}

// ---- the confetti: two cannons in the lower corners, `at` ms after the shot ----

void cannons(Frame &f, uint32_t seed, uint32_t shot, int at, uint64_t now) {
  if (at <= 0 || at >= 5000)
    return;
  const float t = float(at) / 1000, slowed = (1 - decay(2.6f * t)) / 2.6f, drift = 1.2f * std::min(1.0f, t);
  const float alpha = clamp01((5 - t) * 1.5f);
  for (uint32_t i = 0; i < 64; i++) {
    Rng r = rng_of(seed, shot, i, 50);
    const float a = rangef(r, 12, 46);
    const float way = rangef(r, 28, 78) * slowed;
    const float sink = rangef(r, 3.5f, 6.5f);
    const uint32_t shift = r.below(2000);
    const uint32_t period = 500 + r.below(600);
    const float dx = wave(a) * way + drift * sin_phase(uint64_t(at) + i * 90, 1300);
    // A piece of paper that turns: bright flat, dark on edge.
    const float flat = std::fabs(sin_phase(now + shift, period));
    f.mix(i % 2 ? W - dx : dx, H - cowave(a) * way + sink * t + 1.2f * t * t, scaled(kParty[i % 6], 0.35f + 0.65f * flat),
          alpha);
  }
  for (int x : {0, W - 1})
    f.glow(float(x), H - 1, 9, Colorf{255, 220, 150}, decay(t * 7));
}

// ---- the year, in gold ----

void year(Frame &f, int number, int y0, uint64_t now, float alpha) {
  if (alpha <= 0)
    return;
  shade(f, 1, y0 - 1, 33, 15, 0.6f * alpha);
  const float sweep = float(now % 3000) * (70.0f / 3000) - 12;  // a glint that crosses every 3 s
  int place = 3;
  for (int rest = number; place >= 0; rest /= 10, place--) {
    const auto &digit = midnight::kDigits[rest % 10];
    for (int j = 0; j < midnight::kDigitH; j++) {
      // Metal: light at the top, a dark band under the middle.
      const Colorf metal = j < 6 ? mix(Colorf{255, 235, 150}, Colorf{255, 175, 40}, float(j) / 6)
                                 : mix(Colorf{190, 105, 15}, Colorf{255, 200, 80}, float(j - 6) / 6);
      for (int i = 0; i < midnight::kDigitW; i++) {
        if (digit[j][i] == '.')
          continue;
        const int x = 2 + place * 8 + i;
        const float d = std::fabs(float(x) + float(y0 + j) * 0.6f - sweep);
        f.mix(float(x), float(y0 + j), d < 3 ? mix(kWhite, metal, d / 3) : metal, alpha);
      }
    }
  }
}

// ---- the toast: two flutes, their rims leaning toward each other by `lean` pixels ----

constexpr int kFluteH = 19;
constexpr int8_t kFluteHalf[kFluteH] = {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 1, 0, 0, 0, 0, 0, 0, 3};

void flute(Frame &f, uint32_t seed, uint64_t now, int foot, float lean, uint32_t id) {
  const auto middle = [&](int j) { return foot + fx::round_js(lean * float(kFluteH - 1 - j) / (kFluteH - 1)); };
  for (int j = 0; j < kFluteH; j++) {
    const int half = kFluteHalf[j], cx = middle(j);
    const float y = float(4 + j);
    for (int dx = -half; dx <= half; dx++) {
      const float x = float(cx + dx);
      if (j >= 12)  // the stem and the foot
        f.mix(x, y, Colorf{170, 190, 215}, half ? 0.75f : 0.65f);
      else if (dx == -half || dx == half)
        f.mix(x, y, dx < 0 ? Colorf{225, 238, 255} : Colorf{140, 165, 200}, 0.8f);
      else if (j >= 2)
        f.set(x, y, j == 2 ? Colorf{255, 245, 205} : mix(Colorf{255, 200, 70}, Colorf{205, 115, 15}, float(j - 3) / 8));
    }
  }
  for (uint32_t b = 0; b < 6; b++) {  // the bubbles
    const uint32_t period = 1300 + b * 170;
    const auto c = cycle_at(now, period, hash32(seed, id, b) % period);
    const float y = 14 - float(c.at) / float(period) * 7.5f;
    const int j = fx::round_js(y) - 4, dx = int(hash32(seed, id, b, c.index) % 5) - 2;
    if (std::abs(dx) < kFluteHalf[j])
      f.mix(float(middle(j) + dx), y, Colorf{255, 255, 235}, 0.85f);
  }
}

// The flash and the sparks, `at` ms after the glasses touch.
void clink(Frame &f, uint32_t seed, uint32_t number, int at) {
  if (at <= 0 || at >= 1500)
    return;
  const float s = float(at) / 1000;
  f.glow(17, 6, 7, Colorf{255, 235, 170}, decay(float(at) / 160));
  for (uint32_t i = 0; i < 16; i++) {
    Rng r = rng_of(seed, number, i);
    const float a = rangef(r, -52, 52);
    const float way = rangef(r, 6, 17) * s;
    f.splat(17 + wave(a) * way, 5 - cowave(a) * way + 9 * s * s, i % 3 ? Colorf{255, 210, 90} : kWhite, 1 - s / 1.5f);
  }
}

// ---- the countdown ----

constexpr int kRim = 2 * (W + H) - 4;

// The pixels of the edge, clockwise from the middle of the top.
void rim_pixel(int i, int &x, int &y) {
  i = (i + W / 2) % kRim;
  if (i < W)
    x = i, y = 0;
  else if (i < W + H - 1)
    x = W - 1, y = i - W + 1;
  else if (i < 2 * W + H - 2)
    x = 2 * W + H - 3 - i, y = H - 1;
  else
    x = 0, y = kRim - i;
}

// The edge, lit but for the part `gone` (0 to 1).
void rim(Frame &f, float gone, const Colorf &c) {
  const Colorf lit = scaled(c, 0.75f);
  for (int i = 0; i < kRim; i++) {
    int x, y;
    rim_pixel(i, x, y);
    f.put(x, y, float(i) >= gone * kRim ? lit : Colorf{16, 9, 6});
  }
}

// Gold dust drawn to the middle.
void dust(Frame &f, uint32_t seed, uint64_t now, uint32_t period, const Colorf &c) {
  for (uint32_t i = 0; i < 26; i++) {
    const auto k = cycle_at(now, period, hash32(seed, i, 1) % 2000);
    const float u = float(k.at) / float(period), a = float(hash32(seed, i, k.index) & 255), d = 21 * (1 - u * u);
    f.splat(17 + wave(a) * d, 12 + cowave(a) * d * 0.75f, c, 0.5f * u);
  }
}

// `left` ms before midnight, 1 or more.
void countdown(Frame &f, uint32_t seed, uint64_t now, uint32_t left) {
  const uint32_t n = (left + 999) / 1000;  // the seconds shown
  char str[12];
  if (n > 60) {
    sky(f, Colorf{3, 3, 16}, Colorf{20, 8, 34});
    dust(f, seed, now, 4000, kGold);
    // A rocket opens as each minute passes.
    const uint32_t minute = (left + kRiseMs) / 60000, to_go = (left + kRiseMs) % 60000;
    if (now >= kRiseMs)
      shell(f, seed, minute, 60000 - to_go);
    rim(f, float(60000 - (left - 1) % 60000) / 60000, kGold);
    // The colon takes three columns, the digits five.
    std::snprintf(str, sizeof(str), "%u", unsigned(n / 60));
    const int minutes = n >= 600 ? 2 : 1, x = (W - (minutes * 6 + 4 + 11)) / 2;
    const auto line = [&](int dx, int dy, const Colorf &c) {
      text(f, x + dx, 5 + dy, str, 1, 2, c);
      const int colon = x + minutes * 6 + 1 + dx;
      for (int y : {9, 10, 14, 15})
        f.set(float(colon), float(y + dy), c);
      char seconds[12];
      std::snprintf(seconds, sizeof(seconds), "%02u", unsigned(n % 60));
      text(f, colon + 3, 5 + dy, seconds, 1, 2, c);
    };
    line(1, 1, scaled(kGold, 0.25f));
    line(0, 0, Colorf{255, 205, 95});
    return;
  }
  const float into = float(n * 1000 - left) / 1000, beat = decay(into * 5);
  const Colorf hot = n <= 3 ? kRed : n <= 10 ? kOrange : kGold;
  const Colorf ground = mix(Colorf{3, 3, 14}, hot, 0.03f + 0.12f * beat);
  sky(f, ground, ground);
  dust(f, seed, now, n <= 10 ? 1000 : 2000, hot);
  rim(f, into, hot);
  std::snprintf(str, sizeof(str), "%u", unsigned(n));
  if (n < 10 && into < 0.75f) {  // the digit before bursts outwards, two sparks for each cell of the font
    char before[12];
    std::snprintf(before, sizeof(before), "%u", unsigned(n + 1));
    const bool two = n == 9;
    fx::text_pixels(0, 0, before, 1, 1, [&](int i, int j) {
      const float cx = two ? float(6 + i * 2) : float(11 + i * 3), cy = float(3 + j * 3);
      const float k = 1 + 2.2f * into * (1 + unit(seed, n, uint32_t(i), uint32_t(j))), light = 1 - into / 0.75f;
      for (float back : {0.0f, 0.12f})
        f.splat(17 + (cx - 17) * (k - back), 12 + (cy - 12) * (k - back) + 7 * into * into, hot,
                light * (back > 0 ? 0.5f : 1.3f));
    });
  }
  const int sx = n < 10 ? 3 : 2, x = n < 10 ? 10 : 6;
  text(f, x + 1, 3, str, sx, 3, scaled(hot, 0.25f));
  text(f, x, 2, str, sx, 3, mix(hot, kWhite, 0.08f + 0.92f * beat));
}

// ---- the celebration and the finale ----

// BONNE ANNÉE: the letters land one by one, and change colour on the beat.
void wishes(Frame &f, uint32_t at) {
  static constexpr const char *kWords[2] = {"BONNE", "ANNEE"};
  shade(f, 0, 3, W, 20, 0.6f * ease(float(at) / 300));
  for (int line = 0; line < 2; line++)
    for (int i = 0; i < 5; i++) {
      const float u = clamp01((float(at) - float((line * 5 + i) * 110)) / 320);
      if (u <= 0)
        continue;
      const int x = 3 + i * 6, y = 4 + line * 11 - fx::round_js((1 - u) * (1 - u) * 16);
      const Colorf c = mix(kParty[(uint32_t(i + line * 2) + at / 495) % 6], kWhite, 0.25f);
      const char letter[2] = {kWords[line][i], 0};
      text(f, x, y, letter, 1, 1, c);
      if (line == 1 && i == 3) {  // its accent
        f.set(float(x + 2), float(y - 2), c);
        f.set(float(x + 3), float(y - 3), c);
      }
    }
}

// How close the glasses are, 0 to 1: they touch at 1350 and at 4350 ms.
float nearness(float at) {
  const auto once = [&](float from) { return ease((at - from) / 650) * (1 - ease((at - from - 1200) / 1100)); };
  return once(700) + once(3700);
}

// The grand finale, `since` ms after midnight: a white flash, once; then every 24 s a volley, and the year under a full
// sky of fireworks and three shots of confetti.
void finale(Frame &f, uint32_t seed, uint64_t since, int number) {
  const uint32_t show = uint32_t(since / kFinaleMs), t = uint32_t(since % kFinaleMs);
  sky(f, Colorf{3, 3, 18}, Colorf{24, 8, 40});
  shells(f, seed, since + 900, 7);
  for (uint32_t i = 0; i < 8; i++)
    if (t > i * 170)
      shell(f, seed ^ 0x5a17, show * 8 + i, kRiseMs + t - i * 170);
  year(f, number, 6, since, ease((float(t) - 1800) / 700) * (1 - ease((float(t) - 23200) / 700)));
  uint32_t shot = show * 3;
  for (int at : {1800, 7500, 14300})
    cannons(f, seed, shot++, int(t) - at, since);
  if (since < 1500) {
    const float a = decay(float(since) / 230);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++)
        f.mix(float(x), float(y), Colorf{255, 245, 220}, a);
  }
}

// The celebration, every 32 s, under a quieter sky: the wishes, the toast, the year, each with its confetti or sparks.
void celebration(Frame &f, uint32_t seed, uint64_t now, int number) {
  constexpr int kToast = 11000, kYear = 19000;
  const uint32_t show = uint32_t(now / kCelebrationMs);
  const int t = int(now % kCelebrationMs);
  sky(f, Colorf{3, 3, 18}, Colorf{24, 8, 40});
  shells(f, seed, now, t < kToast ? 3 : t < kYear ? 2 : 4);
  if (t < kToast) {
    wishes(f, uint32_t(t));
  } else if (t < kYear) {
    const int at = t - kToast;
    const float lean = nearness(float(at)) * 4;
    flute(f, seed, now, 9, lean, 1);
    flute(f, seed, now, 25, -lean, 2);
    clink(f, seed, show * 2 + 100, at - 1350);
    clink(f, seed, show * 2 + 101, at - 4350);
  } else {
    year(f, number, 6, now, ease(float(t - kYear) / 500));
  }
  uint32_t shot = show * 3;
  for (int at : {1300, 6000, kYear + 500})
    cannons(f, seed, shot++, t - at, now);
}

}  // namespace

MidnightEffect::Part MidnightEffect::part_of(const std::string &name) {
  return name == "finale" ? Part::FINALE : name == "celebration" ? Part::CELEBRATION : Part::COUNTDOWN;
}

MidnightEffect::MidnightEffect(const Params &params)
    : countdown_ms_(uint32_t(std::clamp(param_int(params, "countdown", 600), 10L, 3600L)) * 1000),
      part_(part_of(param_text(params, "part", "countdown"))),
      year_(int(std::clamp(param_int(params, "year", 2027), 1000L, 9999L))) {}

void MidnightEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void MidnightEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  const uint32_t before = part_ == Part::COUNTDOWN ? countdown_ms_ : 0;
  if (part_ == Part::CELEBRATION)
    celebration(f, seed_, elapsed_ms, year_);
  else if (elapsed_ms < before)
    countdown(f, seed_, elapsed_ms, before - uint32_t(elapsed_ms));
  else
    finale(f, seed_, elapsed_ms - before, year_);
  f.out(canvas);
}

void register_midnight(Registry &registry) { registry.effects().add<MidnightEffect>("midnight"); }

}  // namespace zillominee

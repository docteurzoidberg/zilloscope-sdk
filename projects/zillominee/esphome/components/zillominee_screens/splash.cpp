#include "splash.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "../zillominee_effects/kit.h"
#include "../zilloscope_fonts/fonts.h"

namespace zillominee {

using namespace zilloscope;
using namespace kit;

namespace {

constexpr int kStepsPerSecond = 30;  // the shake's own pace, for its hash (the core's step is 33 ms, 30.3 per second)
constexpr int kLetters = 10;
constexpr const char *kWords[] = {"ZILLO", "MINEE"};
constexpr int kWordTops[] = {2, 11};
constexpr uint32_t kCrtMs = 450, kFirstLetterMs = 450, kLetterGapMs = 110, kFallMs = 200;
constexpr int kGround = 19, kBar = 22;

constexpr Color kLegacy[] = {rgb(0xa2, 0x71, 0xff), rgb(0xff, 0x61, 0xb2), rgb(0x61, 0xd3, 0xe3), rgb(0x71, 0xe3, 0x92),
                             rgb(0xeb, 0xd3, 0x20), rgb(0xff, 0x79, 0x30), rgb(0xa2, 0x30, 0x00)};
constexpr Color kRuler = rgb(120, 110, 64), kTick = rgb(90, 82, 48), kShadow = rgb(70, 22, 0);
constexpr Color kDust = rgb(130, 112, 70), kSpark = rgb(190, 240, 255);

// 8 x 8 ordered dither matrix (0 to 63), for the dissolve.
constexpr uint8_t kBayer8[64] = {0,  32, 8,  40, 2,  34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26,
                                 12, 44, 4,  36, 14, 46, 6,  38, 60, 28, 52, 20, 62, 30, 54, 22,
                                 3,  35, 11, 43, 1,  33, 9,  41, 51, 19, 59, 27, 49, 17, 57, 25,
                                 15, 47, 7,  39, 13, 45, 5,  37, 63, 31, 55, 23, 61, 29, 53, 21};

// Megazillo's title gradient, top to bottom of a letter.
Color title(float v) {
  struct Stop {
    float at;
    Color c;
  };
  static constexpr Stop kStops[] = {
      {0, rgb(255, 240, 150)}, {0.35f, rgb(255, 176, 40)}, {0.75f, rgb(235, 90, 20)}, {1, rgb(170, 40, 10)}};
  v = std::clamp(v, 0.0f, 1.0f);
  for (size_t i = 1; i < sizeof(kStops) / sizeof(kStops[0]); i++)
    if (v <= kStops[i].at)
      return mix(kStops[i - 1].c, kStops[i].c, (v - kStops[i - 1].at) / (kStops[i].at - kStops[i - 1].at));
  return kStops[3].c;
}

const Glyph &glyph(char c) { return fonts::HUD_5.glyphs[uint8_t(c) - fonts::HUD_5.first]; }

// Where each letter lands: the words centred, in the 8-bit-hud font.
struct Letter {
  char c;
  int x, y;
  uint32_t start, land;
};
struct Layout {
  Letter letters[kLetters];
  Layout() {
    int n = 0;
    for (int w = 0; w < 2; w++) {
      int width = 0;
      for (const char *p = kWords[w]; *p; p++)
        width += glyph(*p).advance;
      int x = (35 - width) / 2;
      for (const char *p = kWords[w]; *p; p++, n++) {
        const uint32_t start = kFirstLetterMs + uint32_t(n) * kLetterGapMs;
        letters[n] = {*p, x, kWordTops[w], start, start + kFallMs};
        x += glyph(*p).advance;
      }
    }
  }
};
const Layout &layout() {
  static const Layout l;
  return l;
}

// The letter's pixels into the mask, its top at y.
void mask_letter(std::vector<uint8_t> &mask, int w, int h, char c, int x, int y, uint8_t index) {
  const Glyph &g = glyph(c);
  const int row_bytes = (g.width + 7) / 8;
  for (int row = 0; row < g.height; row++)
    for (int col = 0; col < g.width; col++) {
      if (!(fonts::HUD_5.bitmap[g.offset + row * row_bytes + col / 8] & (0x80 >> (col % 8))))
        continue;
      const int px = x + g.x_offset + col, py = y + g.y_offset + row;
      if (px >= 0 && px < w && py >= 0 && py < h)
        mask[py * w + px] = index;
    }
}

// A particle thrown at `born` from (x, y) at (vx, vy) pixels per second, under gravity g, fading over its life.
void particle(Frame &f, uint32_t t, uint32_t born, float life, float x, float y, float vx, float vy, float g,
              const Color &c, int ox, int oy) {
  if (t < born || float(t - born) >= life)
    return;
  const float a = float(t - born) / 1000;
  f.add(x + vx * a + float(ox), y + vy * a + 0.5f * g * a * a + float(oy), c, 1 - float(t - born) / life);
}

}  // namespace

void SplashScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  const uint32_t t = ctx.elapsed_ms;
  const int w = canvas.width(), h = canvas.height();
  light_.assign(size_t(w) * h * 3, 0.0f);
  Frame f(light_, w, h);
  if (t >= kDurationMs) {
    f.out(canvas);
    return;
  }

  if (t < kCrtMs) {  // CRT power-on: a line opening from the middle row, then a band opening and fading
    if (t < 180) {
      const float half = float(t) / 180 * 17.5f;
      for (int x = int(std::floor(17.5f - half)); float(x) < 17.5f + half; x++) {
        f.set(float(x), 12, rgb(255, 255, 235));
        f.set(float(x), 11, rgb(80, 80, 70));
        f.set(float(x), 13, rgb(80, 80, 70));
      }
    } else {
      const float u = float(t - 180) / 270, half = 1 + u * 12;
      for (int y = 0; y < h; y++) {
        const float d = std::fabs(float(y) - 12);
        if (d > half)
          continue;
        const float v = 230 * (1 - u) * (1 - d / (half + 1));
        for (int x = 0; x < w; x++)
          f.put(x, y, {v, v, v * 0.9f});
      }
    }
    f.out(canvas);
    return;
  }

  // The letters falling (ease-in from 16 rows above), and the last landing for the shake.
  const Letter *letters = layout().letters;
  mask_.assign(size_t(w) * h, 0);
  int tops[kLetters];
  uint32_t last_land = 0;
  bool landed = false;
  for (int i = 0; i < kLetters; i++) {
    const Letter &l = letters[i];
    tops[i] = -100;
    if (t < l.start)
      continue;
    const float u = std::min(1.0f, float(t - l.start) / kFallMs);
    tops[i] = fx::round_js(float(l.y) - 16 + 16 * u * u);
    mask_letter(mask_, w, h, l.c, l.x, tops[i], uint8_t(i + 1));
    if (l.land <= t) {
      last_land = std::max(last_land, l.land);
      landed = true;
    }
  }
  // Shake from the last landing: 2.6 pixels decaying by 0.01 per ms, its direction a hash of the step.
  int ox = 0, oy = 0;
  if (landed) {
    const float shake = 2.6f - float(t - last_land) * 0.01f;
    const int step = int(uint64_t(t) * kStepsPerSecond / 1000);
    if (shake > 0) {
      oy = (hashf(step, 7) < 0.5f ? -1 : 1) * int(std::ceil(shake * 0.4f));
      ox = shake > 1.6f ? int(hashf(step, 8) * 3) - 1 : 0;
    }
  }

  if (t > 1700) {  // the ruler ground line, growing from the middle
    const float half = std::min(17.5f, float(t - 1700) * 0.04f);
    for (int x = int(std::floor(17.5f - half)); float(x) < 17.5f + half; x++) {
      f.set(float(x + ox), float(kGround + oy), kRuler);
      if ((x & 3) == 0)
        f.set(float(x + ox), float(kGround + 1 + oy), kTick);
    }
  }

  // The title: shadow, then the gradient with a lit top edge, crossed by the cyan wave and its white front.
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (mask_[y * w + x])
        f.set(float(x + 1 + ox), float(y + 1 + oy), kShadow);
  const bool wave = t > 1800 && t < 3300;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const int m = mask_[y * w + x];
      if (!m)
        continue;
      Color c = title(float(y - tops[m - 1]) / 6);
      if (y == 0 || !mask_[(y - 1) * w + x])
        c = {std::min(255.0f, c.r + 40), std::min(255.0f, c.g + 50), std::min(255.0f, c.b + 40)};
      if (wave) {
        const float d = float(t) - (1850 + float(x + 6) / 0.045f);
        const float k = d < 0 && d > -60 ? 1 + d / 60 : d >= 0 && d < 900 ? 1 - d / 900 : 0;
        if (k > 0) {
          c = mix(c, rgb(150, 235, 255), k);
          if (d >= 0 && d < 120)
            c = mix(c, rgb(255, 255, 255), (1 - d / 120) * 0.8f);
        }
      }
      f.set(float(x + ox), float(y + oy), c);
    }

  // Dust where each letter lands, four grains thrown left and right.
  for (int i = 0; i < kLetters; i++) {
    const Letter &l = letters[i];
    for (int k = 0; k < 4; k++) {
      const float dir = k & 1 ? 1 : -1;
      particle(f, t, l.land, 500 + hashf(i, k * 5) * 400, float(l.x) + hashf(i, k * 5 + 1) * 6, float(l.y + 7),
               dir * (6 + hashf(i, k * 5 + 2) * 12), -(4 + hashf(i, k * 5 + 3) * 10), 50, kDust, ox, oy);
    }
  }
  // Sparks thrown by the wave where it crosses a letter.
  for (int s = 0; s < 24; s++) {
    const uint32_t born = 1850 + uint32_t(s) * 35;
    const float wx = -6 + float(born - 1850) * 0.045f;
    const int sx = fx::round_js(wx + hashf(s, 1) * 3), sy = 2 + int(hashf(s, 2) * 16);
    if (sx < 0 || sx >= w || !mask_[sy * w + sx])
      continue;
    particle(f, t, born, 450 + hashf(s, 3) * 350, float(sx), float(sy), 8 + hashf(s, 4) * 20,
             -(15 + hashf(s, 5) * 30), 140, kSpark, ox, oy);
  }

  if (t > 2900) {  // the legacy colour bar, each colour growing from its middle
    const int bw = fx::round_js(5 * std::min(1.0f, float(t - 2900) / 500));
    for (int i = 0; i < 7; i++)
      for (int y = kBar; y < kBar + 2; y++)
        for (int x = i * 5 + ((5 - bw) >> 1); x < i * 5 + ((5 - bw) >> 1) + bw; x++)
          f.set(float(x), float(y), kLegacy[i]);
  }

  if (t > 4300) {  // the ordered-dither dissolve
    const float threshold = float(t - 4300) / 700 * 64;
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++)
        if (float(kBayer8[((y & 7) << 3) | (x & 7)]) < threshold)
          f.put(x, y, {0, 0, 0});
  }
  f.out(canvas);
}

}  // namespace zillominee

#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "conga.h"

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/palette.h"
#include "../zilloscope_gfx/drawing.h"

namespace zillominee {

using namespace zilloscope;
using fx::Colorf;
using fx::Frame;
using fx::hash32;
using fx::kParty;
using fx::sin_phase;

namespace {

constexpr int W = 35, H = 25, kGround = 21;
constexpr uint32_t kBeatMs = 495;                // about 121 beats a minute
constexpr int kPeople = 7, kGap = 8, kPace = 9;  // pixels between two of them; pixels a second
constexpr uint32_t kPassMs = uint32_t(W + kPeople * kGap + 12) * 1000 / kPace;

// Seen from the side, going right. w pompon and stripe, y hat, h hair, s skin, k eye and shoes, t top, p trousers, b horn
constexpr const char *kLeader[] = {"...w....", "...y....", "..ywy...", "..hhs.b.", "..hsksb.", "..hsssbb",
                                   "...s....", "..ttttt.", "..ttt.s.", "..ttt...", "..ttt..."};
constexpr const char *kFollower[] = {"...w....", "...y....", "..ywy...", "..hhs...", "..hsks..", "..hsss..",
                                     "...s....", "..tttt..", "..tttsss", "..ttt...", "..ttt..."};
constexpr const char *kApart[] = {"..ppp...", "..p.p...", "..k..k.."};
constexpr const char *kTogether[] = {"..ppp...", "...pp...", "...kk..."};
constexpr const char *kKickAhead[] = {"..ppp...", "..p..pk.", "..k....."};
constexpr const char *kKickBehind[] = {"..ppp...", "k.p.p...", ".p..k..."};
constexpr Drawing kLegs[4] = {drawing(kApart), drawing(kTogether), drawing(kKickAhead), drawing(kKickBehind)};
constexpr const char *kDog[] = {"....w...", "...yy...", ".n.nnn..", "n..nnkn.", ".nnnnn..", ".nnnn...", ".n..n..."};

constexpr Ink kInks[] = {{'w', Rgb(255, 255, 255)}, {'y', Rgb(255, 80, 120)}, {'h', Rgb(90, 45, 20)},
                         {'s', Rgb(240, 180, 135)}, {'k', Rgb(35, 20, 30)},   {'t', Rgb(255, 60, 90)},
                         {'p', Rgb(60, 60, 160)},   {'b', Rgb(255, 215, 70)}, {'n', Rgb(205, 135, 65)}};
DRAWING_CHECK(kLeader, kInks);
DRAWING_CHECK(kFollower, kInks);
DRAWING_CHECK(kApart, kInks);
DRAWING_CHECK(kTogether, kInks);
DRAWING_CHECK(kKickAhead, kInks);
DRAWING_CHECK(kKickBehind, kInks);
DRAWING_CHECK(kDog, kInks);
constexpr Inks kColors = make_inks(kInks);
constexpr Rgb kSkins[4] = {{240, 180, 135}, {255, 205, 165}, {150, 92, 60}, {200, 135, 90}};
constexpr Rgb kHairs[4] = {{90, 45, 20}, {255, 205, 70}, {35, 25, 35}, {200, 80, 30}};

// Two garlands across the ceiling, a bulb every third pixel, one in three lit on the beat.
void garlands(Frame &f, uint32_t beat) {
  for (int g = 0; g < 2; g++)
    for (int x = 0; x < W; x++) {
      const float s = float((x + g * 9) % 18) / 18;
      const float y = float(g + fx::round_js(12.8f * s * (1 - s)));
      f.set(float(x), y, Colorf{40, 36, 60});
      if ((x + g * 9) % 3 != 1)
        continue;
      const Colorf &c = kParty[(x / 3 + g) % 6];
      const bool on = (uint32_t(x / 3 + g) + beat) % 3 == 0;
      f.set(float(x), y + 1, mix(Colorf{20, 10, 30}, c, on ? 1.0f : 0.35f));
      if (on)
        f.glow(float(x), y + 1, 2.6f, c, 0.35f);
    }
}

}  // namespace

void CongaEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void CongaEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const auto pass = fx::cycle_at(now, kPassMs, 1500);
  const uint32_t beat = uint32_t(now / kBeatMs), into = uint32_t(now % kBeatMs);
  const bool leftward = pass.index % 2 == 1;
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  f.fill(Colorf{14, 6, 40}, Colorf{48, 12, 58});
  garlands(f, beat);
  for (int y = kGround; y < H; y++)
    for (int x = 0; x < W; x++)
      f.put(x, y, mix(Colorf{90, 40, 60}, Colorf{50, 20, 45}, float(y - kGround) / 4));
  for (uint32_t i = 0; i < 26; i++)  // confetti, on the floor and in the air
    f.set(float(hash32(seed_, i, 1) % W), float(kGround + int(hash32(seed_, i, 2) % 4)), mix(Colorf{60, 25, 45}, kParty[i % 6], 0.55f));
  for (uint32_t i = 0; i < 14; i++) {
    const uint32_t period = 4200 + i * 170;
    const auto k = fx::cycle_at(now, period, hash32(seed_, i, 3) % period);
    const Colorf c = fx::paper(kParty[i % 6], now + hash32(seed_, i, 40) % 2000, 500 + hash32(seed_, i, 41) % 600);
    f.mix(float(hash32(seed_, i, 4, k.index) % W) + sin_phase(k.at, 1700), float(k.at) / float(period) * 22, c, 0.8f);
  }

  const float head = float(pass.at * kPace) / 1000 - 8;  // where the leader is
  const auto put = [&](const Drawing &drawing, const Inks &inks, float x, int y) {
    const int left = fx::round_js(x);
    f.draw(drawing, inks, float(leftward ? W - left - drawing.w : left), float(y), leftward);
  };
  for (int i = kPeople; i >= 0; i--) {  // the last one first: hands go over the back of the one in front
    const float x = head - float(i * kGap);
    if (x > W || x < -9)
      continue;
    if (i == kPeople) {
      put(drawing(kDog), kColors, x - 1, into < kBeatMs * 2 / 5 && (beat + uint32_t(i)) % 2 ? 14 : 15);
      continue;
    }
    const uint32_t h = hash32(seed_, pass.index, uint32_t(i));
    Inks inks = kColors;
    const int top = int((h >> 3) % 6);
    inks.of[int('t')] = fx::rounded(kParty[top]);
    inks.of[int('p')] = fx::rounded(mix(kParty[(top + 3) % 6], Colorf{20, 20, 60}, 0.5f));
    inks.of[int('y')] = fx::rounded(kParty[(h >> 7) % 6]);
    inks.of[int('h')] = kHairs[(h >> 11) % 4];
    inks.of[int('s')] = kSkins[(h >> 14) % 4];
    const int y = into < kBeatMs * 2 / 5 ? 8 : 9;
    put(i ? drawing(kFollower) : drawing(kLeader), inks, x, y);
    inks.of[int('k')] = Rgb(245, 245, 255);  // white shoes
    put(kLegs[beat % 4 == 3 ? 2 + i % 2 : into < kBeatMs / 2 ? 0 : 1], inks, x, y + 11);
  }
  f.out(canvas);
}

void register_conga(Registry &registry) { registry.effects().add<CongaEffect>("conga"); }

}  // namespace zillominee

#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "mirror_ball.h"

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"

namespace zillominee {

using namespace zilloscope;
using fx::clamp01;
using fx::Colorf;
using fx::Frame;
using fx::hash32;
using fx::sin_phase;

namespace {

constexpr int W = 35, H = 25, kX = 17, kY = 10, kR = 7;  // the display, the ball
constexpr uint32_t kBeatMs = 495, kTurnMs = 13000;
constexpr Colorf kWhite{255, 255, 255};
constexpr Colorf kParty[6] = {{255, 60, 90}, {255, 170, 30}, {255, 230, 80}, {60, 220, 120}, {50, 170, 255}, {190, 90, 255}};

}  // namespace

void MirrorBallEffect::start(Canvas &, Rng &rng) {
  seed_ = rng.next();
  ball_.clear();
  constexpr float kEdge = kR + 0.4f;
  for (int y = -kR; y <= kR; y++)
    for (int x = -kR; x <= kR; x++) {
      const float q = float(x * x + y * y) / (kEdge * kEdge);
      if (q > 1)
        continue;
      const float z = fx::sqrt(1 - q);
      Spot s;
      s.x = int8_t(kX + x), s.y = int8_t(kY + y), s.row = uint8_t((y + kR) / 2);
      s.longitude = fx::angle_of(z, (float(x) + 0.01f) / kEdge);  // from the middle: 0 facing us
      s.facing = 0.5f - 0.35f * float(x) / kR - 0.45f * float(y) / kR;
      s.depth = 0.35f + 0.65f * z;
      ball_.push_back(s);
    }
}

void MirrorBallEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const uint32_t bar = uint32_t(now / (kBeatMs * 4));
  const float pulse = fx::decay(float(uint32_t(now % kBeatMs)) * (3.0f / kBeatMs));
  const float turned = float(uint32_t(now % kTurnMs)) * (256.0f / kTurnMs);
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      f.put(x, y, Colorf{7, 2, 16});

  static constexpr float kFrom[4] = {1, 11, 23, 33};  // the beams, swinging
  for (int b = 0; b < 4; b++) {
    const float slope = (b < 2 ? 0.45f : -0.45f) + 0.6f * sin_phase(now + uint32_t(b) * 1300, 5200);
    const float a = 0.3f * (0.65f + 0.35f * pulse);
    f.beam({0, H - 1, kFrom[b], kFrom[b] + slope * (H - 1), 0.6f, 3.7f, a, a * 0.43f}, kParty[(uint32_t(b) + bar) % 6]);
  }
  for (int j = 0; j < 5; j++)  // the spots of the ball on the walls
    for (int i = 0; i < 10; i++) {
      const float a = float(i) * 25.6f + float(j * 11) + turned, z = fx::cowave(a);
      if (z < 0.05f)
        continue;
      const float x = kX + fx::wave(a) * 27, y = kY + float(j - 2) * 5.6f * (0.8f + 0.35f * (1 - z)) + 1;
      const Colorf c = mix(kWhite, kParty[(uint32_t(i + j) + bar) % 6], 0.6f);
      f.splat(x, y, c, z);
      f.splat(x + 1, y, c, 0.7f * z);
    }

  for (int y = 0; y < kY - kR; y++)
    f.put(kX, y, Colorf{90, 90, 110});
  for (const Spot &s : ball_) {
    const int facet = int(fx::wrapf(s.longitude + turned, 256) * (1 / 12.8f));  // 20 facets around
    const uint32_t h = hash32(seed_, s.row, uint32_t(facet));
    const float bright = 0.45f + float(h % 100) / 75;
    Colorf c = mix(Colorf{26, 28, 48}, Colorf{185, 200, 235}, clamp01(s.facing * bright) * s.depth);
    if (h % 4 == 0)
      c = mix(c, kParty[((h >> 5) + bar) % 6], 0.4f);
    // A short glint now and then: a sine to the power of 24.
    const float up = clamp01(sin_phase(now + h % 4000, 1700 + h % 900)), up2 = up * up, up8 = up2 * up2 * up2 * up2;
    f.put(s.x, s.y, mix(c, kWhite, up8 * up8 * up8));
  }
  f.out(canvas);
}

void register_mirror_ball(Registry &registry) { registry.effects().add<MirrorBallEffect>("mirror_ball"); }

}  // namespace zillominee

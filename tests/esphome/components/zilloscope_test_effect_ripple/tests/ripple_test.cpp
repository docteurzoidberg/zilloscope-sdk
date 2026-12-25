// The test project's ripple (../ripple.h): a frame drawn alone is the one played, at any size and any speed, and the rings
// come back every period.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../ripple.h"

using zilloscope::Canvas;
using zilloscope::Params;
using zilloscope::Rng;
using zilloscope_test::RippleEffect;

namespace {

int failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    failures++;
    std::printf("FAIL %s\n", what.c_str());
  }
}

std::vector<uint8_t> alone(const Params &params, uint16_t width, uint16_t height, uint64_t at) {
  Canvas canvas(width, height);
  Rng rng{1};
  RippleEffect effect(params);
  effect.start(canvas, rng);
  effect.render(canvas, at, 33, rng);
  return std::vector<uint8_t>(canvas.data(), canvas.data() + size_t(width) * height * 3);
}

void played(uint16_t width, uint16_t height) {
  const std::string size = std::to_string(width) + " x " + std::to_string(height);
  Canvas canvas(width, height);
  Rng rng{1};
  RippleEffect effect({});
  effect.start(canvas, rng);
  for (uint64_t at = 0; at < 3 * RippleEffect::kPeriod; at += 33) {
    effect.render(canvas, at, 33, rng);
    const auto frame = std::vector<uint8_t>(canvas.data(), canvas.data() + size_t(width) * height * 3);
    check(frame == alone({}, width, height, at), size + ": not the same frame alone, at " + std::to_string(at));
    check(alone({}, width, height, 2 * at) == alone({{"speed", "2"}}, width, height, at),
          size + ": speed 2 is not twice as fast, at " + std::to_string(at));
  }
}

}  // namespace

int main() {
  played(35, 25);
  played(192, 64);
  check(alone({}, 35, 25, 0) == alone({}, 35, 25, RippleEffect::kPeriod), "the rings do not come back");
  check(alone({}, 35, 25, 0) != alone({}, 35, 25, RippleEffect::kPeriod / 2), "the rings do not move");
  std::printf("ripple: %d failure(s)\n", failures);
  return failures ? 1 : 0;
}

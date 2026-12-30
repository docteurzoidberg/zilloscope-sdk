// The Zillominee's countdown (../midnight.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it; midnight, its white flash, comes `countdown` seconds after the start, neither before nor after; the year is
// the one of the nearest New Year.
#include "../midnight.h"
#include "stateless_effect.h"

#include <cstdio>

namespace {

// The light of a frame, 0 to 255 a channel on average.
int light_at(const zilloscope::Params &params, uint64_t now_ms) {
  zillominee::MidnightEffect effect(params);
  zilloscope::Canvas canvas(35, 25);
  zilloscope::Rng rng(20261225);
  effect.start(canvas, rng);
  effect.render(canvas, now_ms, 33, rng);
  long sum = 0;
  for (int i = 0; i < 35 * 25 * 3; i++)
    sum += canvas.data()[i];
  return int(sum / (35 * 25 * 3));
}

int flash_at(const char *what, const zilloscope::Params &params, uint64_t midnight_ms) {
  const int before = light_at(params, midnight_ms - 1), at = light_at(params, midnight_ms);
  std::printf("%s: light %d before midnight, %d at midnight\n", what, before, at);
  if (before < 120 && at > 200)
    return 0;
  std::printf("FAIL %s: no flash at midnight\n", what);
  return 1;
}

// The year shown at a date.
int year_at(const zilloscope::Params &params, int year, int month, int day, int expected) {
  zillominee::MidnightEffect effect(params);
  zilloscope::Canvas canvas(35, 25);
  zilloscope::Rng rng(20261225);
  effect.start(canvas, rng);
  const zilloscope::Sensed sensed;
  zilloscope::EffectContext ctx{0, zilloscope::kStepMs, rng, 0, sensed};
  ctx.clock.valid = true;
  ctx.clock.year = int16_t(year);
  ctx.clock.month = int8_t(month);
  ctx.clock.day = int8_t(day);
  effect.draw_step(canvas, ctx);
  std::printf("%d-%02d-%02d: the year %d\n", year, month, day, effect.year());
  if (effect.year() == expected)
    return 0;
  std::printf("FAIL %d expected\n", expected);
  return 1;
}

}  // namespace

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("midnight", 35 * 25, [] { return zillominee::MidnightEffect({}); });
  // Its last minute, then its finale, within the three minutes that the check plays.
  stateless("midnight, 70 s", 35 * 25, [] { return zillominee::MidnightEffect({{"countdown", "70"}}); });
  stateless("finale", 35 * 25, [] { return zillominee::MidnightEffect({{"part", "finale"}}); });
  stateless("celebration", 35 * 25, [] { return zillominee::MidnightEffect({{"part", "celebration"}}); });
  int failures = stateless.failures();
  failures += flash_at("default", {}, 600000);
  failures += flash_at("10 s", {{"countdown", "10"}}, 10000);
  failures += flash_at("an hour", {{"countdown", "3600"}}, 3600000);
  failures += year_at({}, 2026, 12, 31, 2027);
  failures += year_at({}, 2027, 1, 1, 2027);
  failures += year_at({}, 2031, 12, 31, 2032);
  failures += year_at({{"year", "2050"}}, 2031, 12, 31, 2050);
  return failures ? 1 : 0;
}

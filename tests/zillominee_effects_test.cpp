// Effects of the Zillominee (projects/zillominee/esphome/components/zillominee_effects/):
// - fire against the original (display_effect.h, DisplayFireEffect), copied below as it was: the same frames at every
//   step of the first minutes, through the two-hour swing and after days;
// - aquarium, sapin, snow, aliens and aurora are stateless: a frame drawn alone, at any time, is the one drawn after all the frames
//   before it.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

#include "../projects/zillominee/esphome/components/zillominee_effects/aliens.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/aquarium.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/aurora.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/fire.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/sapin.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/snow.h"

namespace {

int failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    failures++;
    std::printf("FAIL %s\n", what.c_str());
  }
}

// The original, line for line, with its timer as a parameter (it read millis()) and two int overflows written out:
// the hash's, which wraps on the ESP32 and is kept; and periodic_time * 1000, which overflowed past 2 147 483 ms
// (36 min) and turned the intended two-hour swing into jumps: computed without overflow, as fire.cpp does.
class OriginalFire {
 public:
  int max_flame_height = 1000;
  int max_heat_spots = 1000;
  int min_x_attenuation = 500;
  int min_flame_height = 300;
  int min_heat_spots = 300;
  int max_x_attenuation = 500;
  int init_flame_height = 1;
  int init_heat_spots = 1000;
  int init_x_attenuation = 5000;
  int starting_speed = 1000;
  int periodicity = 7200000;

  int apow(int a, int b) { return 1000 + (a - 1000) * b / 1000; }
  int int_lerp(int a, int b, int c) {
    if (c <= 0)
      return a;
    if (c >= 1000)
      return b;
    return (a * (1000 - c) + b * c) / 1000;
  }
  unsigned int rnd(int x, int y) {
    int X = x ^ 64228;
    int Y = y ^ 61356;
    return ((int32_t(int64_t(X) * 71521 + int64_t(Y) * 13547) ^ 35135) % 1000 + 1000) % 1000;
  }
  int noise(int X, int Y, int T, int flame_height, int heat_spots, int x_attenuation) {
    int x = X;
    int n = 0;
    int attenuation = (height_ - Y) * 1000 / height_ * 1000 / flame_height +
                      (x_attenuation == 0 ? 0
                                          : std::max(0, apow(1000 - (X + 1) * (width_ - X) * 4000 /
                                                                        ((width_ + 2) * (width_ + 2)),
                                                             1000000 / x_attenuation)));
    int sum_coeff = 0;
    for (int i = 8; i > 0; i >>= 1) {
      int y = Y + T * 8 / i;
      int rnd_00 = rnd(x / i, y / i);
      int rnd_01 = rnd(x / i, y / i + 1);
      int rnd_10 = rnd(x / i + 1, y / i);
      int rnd_11 = rnd(x / i + 1, y / i + 1);
      int coeff = i;
      int dx = x % i;
      int dy = y % i;
      n += ((rnd_00 * (i - dx) + rnd_10 * dx) * (i - dy) + (rnd_01 * (i - dx) + rnd_11 * dx) * dy) * coeff / (i * i);
      sum_coeff += coeff;
    }
    return std::max(0, apow(n / sum_coeff, 1000000 / heat_spots * 1000 / (attenuation + 1000)) - attenuation);
  }
  uint32_t heat_color(int heat) {
    int r = std::min(255, (int)(heat * 255 / 333));
    int g = std::min(255, std::max(0, (int)((heat - 333) * 255 / 333)));
    int b = std::min(255, std::max(0, (int)((heat - 667) * 255 / 333)));
    return (r << 16) | (g << 8) | b;
  }
  void apply(zilloscope::Canvas &it, uint32_t timer) {
    int begin_time = timer > uint32_t(starting_speed) ? 1000 : (int)(timer * 1000 / starting_speed);
    int periodic_time = (int)(timer % periodicity);
    periodic_time = int(int64_t(periodic_time) * 1000 / periodicity);
    if (periodic_time > 500)
      periodic_time = 1000 - periodic_time;
    int flame_height = int_lerp(int_lerp(init_flame_height, max_flame_height, begin_time), min_flame_height, periodic_time);
    int heat_spots = int_lerp(int_lerp(init_heat_spots, max_heat_spots, begin_time), min_heat_spots, periodic_time);
    int x_attenuation = int_lerp(int_lerp(init_x_attenuation, min_x_attenuation, begin_time), max_x_attenuation, periodic_time);
    for (int x = 0; x < width_; x++) {
      for (int y = 0; y < height_; y++) {
        uint32_t heat = heat_color(noise(x, y, (int)(timer * speed_ / 1000), flame_height, heat_spots, x_attenuation));
        it.set(x, y, zilloscope::Rgb::hex(heat));
      }
    }
  }

 private:
  uint32_t speed_{10};
  uint16_t width_{35};
  uint16_t height_{25};
};

}  // namespace

int main() {
  zilloscope::Canvas ours(35, 25), theirs(35, 25);
  zillominee::FireEffect fire({});
  OriginalFire original;
  zilloscope::Rng rng;
  int compared = 0, different = 0;
  auto compare = [&](uint32_t now_ms) {
    fire.render(ours, now_ms, 33, rng);
    original.apply(theirs, now_ms);
    compared++;
    if (!std::equal(ours.data(), ours.data() + 35 * 25 * 3, theirs.data()))
      different++;
  };
  for (uint32_t step = 0; step < 30 * 120; step++)  // two minutes, start-up ramp included, at 30 frames/s
    compare(step * 1000 / 30);
  for (uint32_t base : {1800000u, 3600000u, 5400000u, 7199000u, 7200000u, 86400000u, 259200000u})
    for (uint32_t step = 0; step < 60; step++)  // through the two-hour swing, after a day and three days
      compare(base + step * 33);
  check(compared > 3900 && different == 0,
        "fire: the same frames as the original (" + std::to_string(different) + " / " + std::to_string(compared) +
            " different)");
  std::printf("zillominee fire: %d frames compared\n", compared);

  // Stateless effects: one instance runs every step for three minutes (more than the aquarium's 75 s loop and three
  // laps of the sleigh); at chosen steps, a fresh instance draws that frame alone. Then single frames after hours,
  // against a fresh instance again.
  auto stateless = [&](const char *name, auto make) {
    auto running = make(), alone = make();
    zilloscope::Canvas a(35, 25), b(35, 25);
    int frames = 0, different = 0, lit = 0;
    for (uint32_t step = 0; step < 30 * 180; step++) {
      const uint32_t now_ms = step * 1000 / 30;
      running.render(a, now_ms, 33, rng);
      if (step % 97 == 0) {
        auto fresh = make();
        fresh.render(b, now_ms, 33, rng);
        frames++;
        if (!std::equal(a.data(), a.data() + 35 * 25 * 3, b.data()))
          different++;
      }
    }
    for (uint32_t now_ms : {3600000u, 36000000u, 360000000u}) {
      running.render(a, now_ms, 33, rng);
      alone.render(b, now_ms, 33, rng);
      frames++;
      if (!std::equal(a.data(), a.data() + 35 * 25 * 3, b.data()))
        different++;
    }
    for (int i = 0; i < 35 * 25 * 3; i++)
      lit += a.data()[i] > 0;
    check(different == 0, std::string(name) + ": a frame drawn alone is the same (" + std::to_string(different) +
                              " / " + std::to_string(frames) + " different)");
    check(lit > 35 * 25, std::string(name) + ": still drawing after 100 hours (" + std::to_string(lit) +
                             " lit channels)");
    std::printf("zillominee %s: %d frames compared\n", name, frames);
  };
  stateless("aquarium", [] { return zillominee::AquariumEffect({}); });
  stateless("sapin", [] { return zillominee::SapinEffect({}); });
  stateless("snow", [] { return zillominee::SnowEffect({}); });
  stateless("aliens", [] { return zillominee::AliensEffect({}); });
  stateless("aurora", [] { return zillominee::AuroraEffect({}); });
  std::printf("zillominee effects: %d failure(s)\n", failures);
  return failures ? 1 : 0;
}

// Effects of the Zillominee (projects/zillominee/esphome/components/zillominee_effects/):
// - aquarium, sapin, snow, aliens, aurora, warp, sunset and the styles of matrix, plasma, bricks and life are stateless: a
//   frame drawn alone, at any time, is the one drawn after all the frames before it.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "../projects/zillominee/esphome/components/zillominee_effects/bricks.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/life.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/plasma.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/sunset.h"
#include "../projects/zillominee/esphome/components/zillominee_effects/warp.h"

namespace {

int failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    failures++;
    std::printf("FAIL %s\n", what.c_str());
  }
}

}  // namespace

int main() {
  zilloscope::Rng rng;
  // Stateless effects: one instance runs every step for three minutes (more than the aquarium's 75 s loop and three
  // laps of the sleigh); at chosen steps, a fresh instance draws that frame alone. Then single frames after hours,
  // against a fresh instance again.
  auto stateless = [&](const char *name, auto make, int min_lit = 35 * 25) {
    auto running = make(), alone = make();
    zilloscope::Canvas a(35, 25), b(35, 25);
    int frames = 0, different = 0, lit = 0;
    for (uint32_t step = 0; step < 30 * 180; step++) {
      const uint64_t now_ms = step * 1000 / 30;
      running.render(a, now_ms, 33, rng);
      if (step % 97 == 0) {
        auto fresh = make();
        fresh.render(b, now_ms, 33, rng);
        frames++;
        if (!std::equal(a.data(), a.data() + 35 * 25 * 3, b.data()))
          different++;
      }
    }
    for (uint64_t now_ms : {3600000u, 36000000u, 360000000u, 2592000000u}) {  // up to 30 days
      running.render(a, now_ms, 33, rng);
      alone.render(b, now_ms, 33, rng);
      frames++;
      if (!std::equal(a.data(), a.data() + 35 * 25 * 3, b.data()))
        different++;
      if (now_ms == 360000000u)  // the frame after 100 hours (others light more or fewer LEDs, as they come)
        for (int i = 0; i < 35 * 25 * 3; i++)
          lit += a.data()[i] > 0;
    }
    check(different == 0, std::string(name) + ": a frame drawn alone is the same (" + std::to_string(different) +
                              " / " + std::to_string(frames) + " different)");
    check(lit > min_lit, std::string(name) + ": still drawing after 100 hours (" + std::to_string(lit) +
                             " lit channels)");
    std::printf("zillominee %s: %d frames compared\n", name, frames);
  };
  stateless("plasma megazillo", [] { return zillominee::PlasmaEffect({}); });
  stateless("plasma rainbow", [] { return zillominee::PlasmaEffect({{"style", "rainbow"}}); });
  stateless("plasma lava", [] { return zillominee::PlasmaEffect({{"style", "lava"}}); });
  stateless("plasma neon", [] { return zillominee::PlasmaEffect({{"style", "neon"}}); }, 35 * 3);
  stateless("warp", [] { return zillominee::WarpEffect({}); }, 35);
  stateless("warp tunnel colors", [] {
    return zillominee::WarpEffect({{"hud", "false"}, {"tunnel", "true"}, {"colors", "true"}});
  }, 35);
  stateless("sunset", [] { return zillominee::SunsetEffect({}); });
  stateless("sunset cycle city sea", [] {
    return zillominee::SunsetEffect({{"cycle", "true"}, {"background", "city"}, {"foreground", "sea"}});
  });

  stateless("life", [] { return zillominee::LifeEffect({}); }, 35);
  stateless("life mandala", [] { return zillominee::LifeEffect({{"style", "mandala"}}); }, 35);
  stateless("life machines", [] { return zillominee::LifeEffect({{"style", "machines"}}); }, 35);
  stateless("life speed 4", [] { return zillominee::LifeEffect({{"speed", "4"}}); }, 35);
  stateless("bricks", [] { return zillominee::BricksEffect({}); }, 35);
  stateless("bricks duel", [] { return zillominee::BricksEffect({{"style", "duel"}}); }, 35);
  stateless("bricks pictures", [] { return zillominee::BricksEffect({{"style", "pictures"}}); }, 35);
  stateless("bricks pictures speed 4", [] {
    return zillominee::BricksEffect({{"style", "pictures"}, {"speed", "4"}});
  }, 35);

  std::printf("zillominee effects: %d failure(s)\n", failures);
  return failures ? 1 : 0;
}

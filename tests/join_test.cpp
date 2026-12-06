// A mirror that joins an effect long after its start (a dashboard opened while the effect runs) draws the device's
// pixels: for every effect of a project's configuration (its generated zilloscope_config.h, one build of this file per
// configuration: CMakeLists.txt), the device runs the effect for kJoinAfter steps, more than the controller replays
// (Controller::kMaxCatchUpSteps); then a fresh mirror follows its display state, and their frames are compared.
// A live effect that saves its state (Effect::saves_state) runs again, every capability the display enables present
// and their values moving: the late mirror then gets a snapshot and the values of each step since (live_state.h), and
// must draw the device's frames too.
//
//   zs_<name>_join_test [--diverging <effect>,<effect>...]
//       exit 1 if an effect differs, or if one said diverging (a known fault, to be fixed) no longer does
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "zilloscope_config.h"

namespace {

using zilloscope::Controller;

constexpr uint32_t kJoinAfter = 4000;  // steps of the effect before the mirror joins (2 min 12 s)
constexpr uint32_t kCompared = 60;     // steps compared once it joined
constexpr uint32_t kFirstStep = 54412727;  // any step: 2026-11-26 07:59:30 UTC
constexpr uint32_t kLiveCompared = 2000;   // steps compared for a live effect followed from a snapshot

zilloscope::WallClock noon() {
  zilloscope::WallClock c;
  c.valid = true;
  c.year = 2026;
  c.month = 11;
  c.day = 26;
  c.weekday = 4;
  c.hour = 12;
  return c;
}

struct Registered {
  zilloscope::Registry registry;
  Registered() { zilloscope_config::register_types(registry); }
};

struct Display {
  Registered types;
  zilloscope::ControllerConfig config{zilloscope_config::controller_config()};
  Controller controller{config, types.registry};

  explicit Display(bool mirror) {
    zilloscope_config::configure(controller);
    controller.setup();
    if (mirror)
      controller.set_mirror_mode();
  }
};

uint64_t pixels_differing(const zilloscope::Canvas &a, const zilloscope::Canvas &b) {
  uint64_t count = 0;
  const size_t lights = size_t(a.width()) * a.height();
  for (size_t i = 0; i < lights; i++)
    count += std::memcmp(a.data() + i * 3, b.data() + i * 3, 3) != 0;
  return count;
}

// Pixels the late mirror drew otherwise than the device, over kCompared steps; -1 if the effect did not start.
int64_t join(const std::string &effects_mode, const std::string &effect) {
  Display device(false);
  uint32_t step = kFirstStep;
  auto tick = [&](Display &d) {
    d.controller.set_time(noon());
    d.controller.tick(step);
  };
  for (int i = 0; i < 400; i++, step++)  // the splash, then the default mode
    tick(device);
  if (!device.controller.call("mode", {{"name", effects_mode}}) ||
      !device.controller.call("start_effect", {{"name", effect}}))
    return -1;
  for (uint32_t i = 0; i < kJoinAfter; i++, step++)
    tick(device);
  Display mirror(true);
  int64_t differing = 0;
  for (uint32_t i = 0; i < kCompared; i++, step++) {
    tick(device);
    mirror.controller.set_time(noon());
    mirror.controller.mirror(device.controller.display_state(), device.controller.notification_text());
    mirror.controller.tick(step);
    differing += int64_t(pixels_differing(mirror.controller.frame(), device.controller.frame()));
  }
  return device.controller.effect() == effect ? differing : -1;
}

// A live effect that saves its state, joined late from a snapshot: the pixels the mirror drew otherwise over
// kLiveCompared steps; -1 if the effect is not one (no snapshot), -2 if the mirror did not know a frame.
int64_t join_live(const std::string &effects_mode, const std::string &effect) {
  Display device(false);
  std::vector<std::pair<uint32_t, zilloscope::Sensed>> values;
  device.controller.set_live_recorder(
      [&](uint32_t at, const zilloscope::Sensed &sensed, zilloscope::CapabilityMask) { values.emplace_back(at, sensed); });
  zilloscope::Rng moving(99);
  zilloscope::Sensed sensed;
  uint32_t step = kFirstStep;
  auto tick = [&]() {
    // tilted to and fro, now and then a tap; the other values moving too
    sensed.acceleration[0] = float(int(moving.below(401)) - 200) / 256;
    sensed.acceleration[1] = float(int(moving.below(65)) + 192) / 256;
    sensed.acceleration[2] = float(int(moving.below(129)) - 64) / 256;
    if (moving.below(60) == 0)
      sensed.taps++;
    sensed.lux = float(moving.below(800));
    sensed.presence = moving.below(2) == 0;
    sensed.sound_level = -float(moving.below(800)) / 10;
    device.controller.set_sensed(sensed);
    device.controller.set_time(noon());
    device.controller.tick(step++);
  };
  for (int i = 0; i < 400; i++)
    tick();
  for (size_t i = 0; i < zilloscope::kCapabilityCount; i++)
    if (device.controller.capabilities_enabled() & zilloscope::capability_bit(zilloscope::Capability(i)))
      device.controller.set_capability_present(zilloscope::Capability(i), true);
  if (!device.controller.call("mode", {{"name", effects_mode}}) ||
      !device.controller.call("start_effect", {{"name", effect}}))
    return -1;
  std::vector<uint8_t> snapshot;
  tick();
  if (!device.controller.live_snapshot(snapshot))
    return -1;  // not a live effect that saves its state
  for (uint32_t i = 0; i < kJoinAfter; i++)
    tick();
  if (!device.controller.live_snapshot(snapshot))
    return -1;
  size_t fed = values.size();  // the values after the snapshot's step
  Display mirror(true);
  if (!mirror.controller.live_state(snapshot.data(), snapshot.size()))
    return -2;
  int64_t differing = 0;
  for (uint32_t i = 0; i < kLiveCompared; i++) {
    tick();
    mirror.controller.set_time(noon());
    mirror.controller.mirror(device.controller.display_state(), device.controller.notification_text());
    for (; fed < values.size(); fed++)
      mirror.controller.live_sensed(values[fed].first, values[fed].second);
    mirror.controller.tick(step - 1);
    if (!mirror.controller.frame_known())
      return -2;
    differing += int64_t(pixels_differing(mirror.controller.frame(), device.controller.frame()));
  }
  return differing;
}

}  // namespace

int main(int argc, char **argv) {
  std::set<std::string> diverging;
  if (argc == 3 && std::strcmp(argv[1], "--diverging") == 0) {
    std::stringstream list(argv[2]);
    for (std::string name; std::getline(list, name, ',');)
      diverging.insert(name);
  } else if (argc != 1) {
    std::printf("usage: zs_<name>_join_test [--diverging <effect>,<effect>...]\n");
    return 2;
  }
  Display probe(false);
  std::string effects_mode;
  for (const std::string &mode : probe.controller.modes())
    if (std::strcmp(probe.controller.mode_type(mode), "effects") == 0)
      effects_mode = mode;
  int failures = 0, effects = 0, live = 0;
  for (const std::string &effect : probe.controller.effects()) {
    effects++;
    const int64_t differing = join(effects_mode, effect);
    const bool expected = diverging.count(effect) > 0;
    if (differing < 0) {
      std::printf("FAIL %s: the effect did not start\n", effect.c_str());
      failures++;
    } else if (differing > 0 && !expected) {
      std::printf("FAIL %s: a mirror joining after %u steps draws %lld pixel(s) otherwise over %u steps\n",
                  effect.c_str(), kJoinAfter, (long long)differing, kCompared);
      failures++;
    } else if (differing == 0 && expected) {
      std::printf("FAIL %s: said diverging, but the late mirror draws the same: take it off the list\n", effect.c_str());
      failures++;
    } else if (expected) {
      std::printf("known %s: %lld pixel(s) otherwise (diverging, to be fixed)\n", effect.c_str(), (long long)differing);
    }
    const int64_t live_differing = join_live(effects_mode, effect);
    if (live_differing == -2) {
      std::printf("FAIL %s: a mirror joining from a snapshot does not know a frame\n", effect.c_str());
      failures++;
    } else if (live_differing > 0) {
      std::printf("FAIL %s: a mirror joining from a snapshot draws %lld pixel(s) otherwise over %u steps\n",
                  effect.c_str(), (long long)live_differing, kLiveCompared);
      failures++;
    }
    live += live_differing >= 0;
  }
  std::printf("%s join: %d effect(s), %d live followed from a snapshot, %zu known to diverge, %d failure(s)\n",
              zilloscope_config::kProject, effects, live, diverging.size(), failures);
  return failures ? 1 : 0;
}

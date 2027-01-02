#pragma once
// Helpers of the native tests around the test project (esphome/components/zilloscope_test): registration,
// configuration of a test device, a fixed time, frame hashes.
#include "../components/zilloscope/core.h"
#include "esphome/components/zilloscope_test/test_project.h"

namespace zilloscope_test {

using namespace zilloscope;

// What every test device registers: the core, its modes, the test project.
inline void register_all(Registry &registry) {
  zilloscope_register(registry);
  zilloscope_mode_clock_register(registry);
  zilloscope_mode_weather_register(registry);
  test_project_register(registry);
}

// Screen colours: the slot's index + 1 in red, so that a frame tells which slot drew it.
inline uint32_t slot_color(Slot slot) { return uint32_t(size_t(slot) + 1) << 16; }

// The configuration of a test device, the way the ESPHome binding and the generated configurations write it.
// Modes: "time" (clock), "meteo" (weather), "effects"; effects: "sparks", "fill".
inline void configure(Controller &controller, uint32_t splash_ms = 600) {
  for (size_t i = 0; i < size_t(Slot::COUNT); i++) {
    Params params{{"color", std::to_string(slot_color(Slot(i)))}, {"label", slot_name(Slot(i))}};
    if (Slot(i) == Slot::SPLASH)
      params["duration_ms"] = std::to_string(splash_ms);
    if (Slot(i) == Slot::UNAVAILABLE)
      controller.set_screen(slot_name(Slot(i)), "test_unavailable", {});
    else
      controller.set_screen(slot_name(Slot(i)), "test_screen", params);
  }
  controller.set_screen(kNotificationSlot, "test_notification", {});
  controller.add_mode("time", "clock", {{"view", "test_clock"}});
  controller.add_mode("meteo", "weather",
                      {{"view", "test_weather"}, {"entity", "weather.home"}, {"low_entity", "sensor.low"}});
  controller.add_mode("effects", "effects", {});
  controller.add_effect("sparks", "sparks", {});
  controller.add_effect("fill", "fill", {{"color", "0x405060"}});
}

inline WallClock noon() {
  WallClock clock;
  clock.valid = true;
  clock.year = 2026;
  clock.month = 11;
  clock.day = 27;
  clock.weekday = 5;
  clock.hour = 12;
  clock.minute = 34;
  clock.second = 56;
  return clock;
}

inline uint32_t frame_hash(const Canvas &canvas) {
  uint32_t hash = 2166136261u;
  const uint8_t *p = canvas.data();
  for (size_t i = 0; i < size_t(canvas.width()) * canvas.height() * 3; i++) {
    hash ^= p[i];
    hash *= 16777619u;
  }
  return hash;
}

}  // namespace zilloscope_test

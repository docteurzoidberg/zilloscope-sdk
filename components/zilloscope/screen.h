#pragma once
// Screens: what the controller shows outside the modes, one per slot. Each project brings all of them, drawn for its
// resolution: the core has none, and the configuration is refused if a slot is missing (zilloscope/__init__.py).
//
// Determinism: splash and waiting screens may keep a state: they are created again at their state's start step, with a
// generator seeded from (seed, slot, start step), and a mirror joining late replays them. The other screens are
// created once, keep no state from one step to the next, and get a generator seeded from (seed, slot, step).
#include <cstdint>
#include <string>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"
#include "types.h"

namespace zilloscope {

enum class Slot : uint8_t { SPLASH, WAITING, OTA, STREAM_WAITING, STREAM_REMOTE, OFFLINE, COUNT };
// "splash", "waiting", "ota", "stream_waiting", "stream_remote", "offline"; the notification slot is "notification".
const char *slot_name(Slot slot);
bool slot_from_name(const std::string &name, Slot &slot);
constexpr const char *kNotificationSlot = "notification";

struct ScreenContext {
  uint32_t elapsed_ms;  // splash, waiting: since the screen started; others: the step's time (step x kStepMs)
  uint32_t dt_ms;       // kStepMs
  const WallClock &clock;
  Rng &rng;             // see above
  const char *status;   // waiting: "STARTING" or "SYNCING TIME"; offline: "SINCE 14:32" or ""; ota: "", "DONE" or
                        // "ERROR"; else ""
  float progress{0};    // ota: 0 to 1
};

class Screen {
 public:
  virtual ~Screen() = default;
  virtual void start(Canvas &canvas, Rng &rng) {}
  virtual void render(Canvas &canvas, const ScreenContext &ctx) = 0;
  // Splash: how long it lasts, decided here so that the lifecycle (and every mirror) ends it at the same step.
  virtual uint32_t duration_ms() const { return 0; }
};

class NotificationScreen {
 public:
  virtual ~NotificationScreen() = default;
  // ctx.elapsed_ms: since the notification started. Returns false once it is over (a blank frame at its end).
  virtual bool render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) = 0;
};

}  // namespace zilloscope

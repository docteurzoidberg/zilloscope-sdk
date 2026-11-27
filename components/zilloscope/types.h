#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zilloscope {

enum class State : uint8_t { BOOT, SPLASH, MAIN, NOTIFY, OTA, SHUTDOWN };
const char *state_name(State state);

// Local wall clock, given by the platform (ESPHome time component, or the simulator).
struct WallClock {
  bool valid{false};
  int16_t year{0};
  int8_t month{0};    // 1..12
  int8_t day{0};      // 1..31
  int8_t weekday{0};  // 0 = Sunday
  int8_t hour{0};
  int8_t minute{0};
  int8_t second{0};
};

enum class NotificationType : uint8_t { INFO = 0, WARNING = 1, ALERT = 2, TEXT = 4 };
// The notification types as Home Assistant lists them (notification type select), and their numbers for notify.
inline constexpr const char *kNotificationTypeNames[] = {"info", "warning", "alert", "text"};
inline constexpr int kNotificationTypeValues[] = {0, 1, 2, 4};
inline constexpr size_t kNotificationTypeCount = 4;

struct Notification {
  int type{0};
  std::string text;
  uint32_t timeout_ms{0};   // 0: one scroll pass (or 4 s if the text fits)
  uint32_t since_step{0};   // step at which it was shown
};

// Time base shared by the device, the simulator and every mirror (HA card, simulator page): fixed steps of
// kStepMs numbered from the Unix epoch (epoch_ms / kStepMs, wrapping at 2^32, every ~4.5 years). Animations only
// use step differences, so the wrap is harmless.
constexpr uint32_t kStepMs = 33;
inline uint32_t step_of_epoch_ms(uint64_t epoch_ms) { return uint32_t(epoch_ms / kStepMs); }
// The time shown during a step is the time at its start, not the time it is computed at: a step can straddle a
// second, and the device and its mirrors compute it at different moments. Feed set_time() with this.
inline uint64_t step_start_ms(uint64_t epoch_ms) { return epoch_ms - epoch_ms % kStepMs; }

struct ControllerConfig {
  uint16_t width{192};
  uint16_t height{64};
  std::string default_mode{"clock"};
  bool splash{true};
  uint32_t boot_min_ms{3000};
  std::vector<std::string> modes{"clock", "weather", "effects"};
  std::vector<std::string> effects;  // empty: every known effect
  // Shared by the device and its mirrors: with the step at which a scene starts, it fixes every random draw.
  uint32_t seed{0x4d5a4c4f};
  // Panel brightness at 100 % (0..255): the cap the Home Assistant percentage is taken of.
  uint8_t max_brightness{255};
  // Stream mode: first E1.31 universe (73 universes of 170 lights for 192 x 64).
  uint16_t e131_universe{1};
};

}  // namespace zilloscope

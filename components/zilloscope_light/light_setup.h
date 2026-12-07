#pragma once
// The light capability's setup assistant (setup.h; PLAN-CAPABILITIES H19), platform-free: it learns the automatic
// brightness's curve (auto_brightness.h). One step, done as many times as there are rooms' lights: at the light of the
// moment, the user sets the brightness that suits them (a slider; the display shows it at once, under Home
// Assistant's Brightness number, which stays the ceiling), then keeps it: the point {lux, brightness} is added to the
// curve, or takes the place of the one at a close illuminance (kNear). The last choice wins: the points it contradicts
// (darker with a higher brightness, lighter with a lower one) go. Two points at least; a session starts from the curve
// in use (learned, else the YAML's), so the curve can be learned over several sessions.
// Its result, the points, takes the place of the YAML curve's points (its smoothing, hysteresis and floor stay).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../zilloscope/setup.h"
#include "auto_brightness.h"

namespace zilloscope {

struct CurvePoint {
  float lux, percent;
};

// The points as the result keeps them, "lux:percent,..." by increasing lux; and read back (false if malformed, not
// increasing, empty or over AutoBrightness::kMaxPoints).
std::string curve_points_text(const std::vector<CurvePoint> &points);
bool parse_curve_points(const std::string &text, std::vector<CurvePoint> &points);
// A point kept: it replaces the one at a close illuminance (within kNear decades), the ones it contradicts go, and
// when the curve is full the nearest one gives way; the points stay by increasing lux.
constexpr float kNear = 0.3f;  // decades of lux: a factor of 2
void keep_curve_point(std::vector<CurvePoint> &points, CurvePoint point);

class LightProcedure : public SetupProcedure {
 public:
  // `yaml`: the curve of the shared YAML (count 0: none), whose other settings the learned points keep.
  explicit LightProcedure(const AutoBrightness &yaml);
  const SetupInfo &info() const override { return info_; }
  void begin(const StepContext &context) override;
  void on_step(size_t index, const StepContext &context, SetupValues &live) override;
  void on_command(size_t index, const std::string &key, const std::string &value) override;
  bool ready(size_t index) const override;
  SetupValues result() const override;
  void use(const SetupValues &kept) override;

  // The curve in use: the YAML's, its points replaced by the learned ones
  const AutoBrightness &curve() const { return curve_; }
  // Counts the curves put in use (use): the follower starts again on a new one
  uint32_t curve_number() const { return curve_number_; }
  // While a session runs, the brightness it shows (percent), at the step `step`; negative: none
  float preview(uint32_t step) const { return session_ && step == last_step_ ? preview_ : -1.0f; }

 private:
  static std::vector<CurvePoint> points_of(const AutoBrightness &curve);

  SetupInfo info_;
  AutoBrightness yaml_, curve_;
  std::vector<CurvePoint> points_;  // the session's
  bool session_{false}, kept_one_{false}, moved_{false};
  float lux_{0}, preview_{100};
  uint32_t last_step_{0};
  uint32_t curve_number_{0};
};

}  // namespace zilloscope

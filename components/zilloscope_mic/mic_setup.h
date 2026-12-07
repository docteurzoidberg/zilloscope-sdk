#pragma once
// The mic capability's setup assistant (setup.h; PLAN-CAPABILITIES H18), platform-free. Two steps:
//   1. a quiet room: the sound level averaged over 5 s, the floor;
//   2. a loud noise (hands, a voice): its loudest level, the ceiling, at least kMinRange above the floor.
// Its result, the floor and the ceiling in dBFS, brings the level between 0 and 1 (Sensed::loudness; MicExtension::
// correct), for the effects that follow the sound.
#include <cstddef>
#include <cstdint>

#include "../zilloscope/setup.h"

namespace zilloscope {

// Without a setup: a quiet room around -60 dBFS, a loud noise around -20
constexpr float kDefaultFloor = -60.0f, kDefaultCeiling = -20.0f;
constexpr float kMinRange = 10.0f;  // dB: a ceiling closer to the floor than this is not taken

// The level between the floor (0) and the ceiling (1), clamped; 0 when the range is not one.
float loudness_of(float level, float floor, float ceiling);

class MicProcedure : public SetupProcedure {
 public:
  static constexpr uint32_t kQuietSteps = 152;  // 5 s

  MicProcedure();
  const SetupInfo &info() const override { return info_; }
  void begin(const StepContext &context) override;
  void on_step(size_t index, const StepContext &context, SetupValues &live) override;
  bool ready(size_t index) const override;
  SetupValues result() const override;
  void use(const SetupValues &kept) override;

  float floor() const { return floor_; }
  float ceiling() const { return ceiling_; }

 private:
  SetupInfo info_;
  uint32_t quiet_count_{0};
  double quiet_sum_{0};
  float measured_floor_{0}, peak_{-1000};
  float floor_{kDefaultFloor}, ceiling_{kDefaultCeiling};
};

}  // namespace zilloscope

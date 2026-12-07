#pragma once
// The presence capability's setup assistant (setup.h; PLAN-CAPABILITIES H23), platform-free. One step: the sensor's
// state live, to check it (walk out, come back: the assistant says when it saw both), and the delay after which the
// display goes dark without anyone (a slider in minutes, 0: never). Its result, the delay, takes the place of the
// shared YAML's when_absent: after (which stays the default). While it runs, the rule darkens nothing: the user walks
// out to check the sensor.
#include <cstddef>
#include <cstdint>
#include <string>

#include "../zilloscope/setup.h"

namespace zilloscope {

class PresenceProcedure : public SetupProcedure {
 public:
  static constexpr float kMaxMinutes = 60;

  // `yaml_ms`: the shared YAML's when_absent: after (0: no rule)
  explicit PresenceProcedure(uint32_t yaml_ms);
  const SetupInfo &info() const override { return info_; }
  void begin(const StepContext &context) override;
  void on_step(size_t index, const StepContext &context, SetupValues &live) override;
  void on_command(size_t index, const std::string &key, const std::string &value) override;
  SetupValues result() const override;
  void use(const SetupValues &kept) override;

  // The delay in use: the one kept, else the YAML's (0: never)
  uint32_t absent_off_ms() const { return delay_ms_; }
  // Whether a session runs at the step `step` (the rule then darkens nothing)
  bool running(uint32_t step) const { return session_ && (step == last_step_ || step == last_step_ + 1); }

 private:
  SetupInfo info_;
  uint32_t yaml_ms_, delay_ms_;
  bool session_{false};
  uint32_t last_step_{0};
  float minutes_{0};  // the slider's
  bool known_{false}, someone_{false}, left_{false}, back_{false};
  uint32_t changed_step_{0};
};

// "never", "30 s", "5 min", "1 h"
std::string presence_delay_text(uint32_t ms);

}  // namespace zilloscope

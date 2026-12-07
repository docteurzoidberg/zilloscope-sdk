#pragma once
// The speaker capability's setup assistant (setup.h; PLAN-CAPABILITIES H21), platform-free. One step: a trial of the
// sound of each notification type that sounds (a button each: the SOUND event at once, whatever the quiet hours), and
// the volume of these chimes (a slider, the trials at that volume). Its result, the chimes' volume, applies to them
// only: the player's own volume stays Home Assistant's (the binding sets the player's announcement volume for a chime,
// then gives back the one before).
#include <cstddef>
#include <cstdint>
#include <string>

#include "../zilloscope/setup.h"

namespace zilloscope {

class SpeakerProcedure : public SetupProcedure {
 public:
  static constexpr float kStartVolume = 50;  // percent: the slider's start without a volume kept

  // `notifications`: the mask of the notification types that sound (bit n for kNotificationTypeNames[n])
  explicit SpeakerProcedure(uint32_t notifications);
  const SetupInfo &info() const override { return info_; }
  void begin(const StepContext &context) override;
  void on_step(size_t index, const StepContext &context, SetupValues &live) override;
  void on_command(size_t index, const std::string &key, const std::string &value) override;
  SetupValues result() const override;
  void use(const SetupValues &kept) override;

  // The chimes' volume in percent: during a session the slider's, else the one kept; NaN: none (the player's)
  float volume() const;
  // The notification type whose trial is asked for (its name), taken once; "" without one
  std::string take_trial();

 private:
  SetupInfo info_;
  float kept_;            // NaN: none
  float session_volume_;  // NaN: no session
  std::string trial_, last_;
};

}  // namespace zilloscope

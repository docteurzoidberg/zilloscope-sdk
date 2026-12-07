#pragma once
// Binding of the motion capability (__init__.py): the acceleration of ESPHome's motion component, and the taps on the
// frame, counted here from it.
#include <cmath>

#include "esphome/components/motion/motion_component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include "../zilloscope/capability_esphome.h"
#include "motion_extension.h"

namespace esphome::zilloscope_esphome {

class MotionBinding : public CapabilityBinding {
 public:
  MotionBinding() : CapabilityBinding(::zilloscope::Capability::MOTION) {}
  void set_motion(motion::MotionComponent *motion) { this->motion_ = motion; }
  void set_tap_threshold(float g) { this->tap_threshold_ = g; }
  void setup() override {
    this->motion_->add_listener([this](const motion::MotionData &data) { this->update_(data); });
  }
  void dump_config() override {
    ESP_LOGCONFIG("zilloscope.motion", "Capability motion: ESPHome's motion component, taps above %.2f g, %u so far",
                  this->tap_threshold_, unsigned(this->sensed_().taps));
  }

 protected:
  // A tap stands out of the gravity, which moves slowly: the readings' mean over about a quarter of a second
  static constexpr float kGravityWeight = 0.2f;
  static constexpr uint32_t kTapGapMs = 300;  // one knock rings a while: a single tap

  void update_(const motion::MotionData &data) {
    const float *a = data.acceleration;
    const bool present = std::isfinite(a[0]) && std::isfinite(a[1]) && std::isfinite(a[2]);
    if (present) {
      ::zilloscope::Sensed &sensed = this->sensed_();
      for (int i = 0; i < 3; i++)
        sensed.acceleration[i] = a[i];
      if (this->gravity_known_) {
        const float dx = a[0] - this->gravity_[0], dy = a[1] - this->gravity_[1], dz = a[2] - this->gravity_[2];
        const float jolt = std::sqrt(dx * dx + dy * dy + dz * dz);
        this->parent_->raw_peak("motion.jolt", jolt);  // what the setup assistant measures (motion_setup.h)
        const uint32_t now = millis();
        if (jolt >= this->threshold_() && now - this->last_tap_ms_ >= kTapGapMs) {
          this->last_tap_ms_ = now;
          sensed.taps++;
          ESP_LOGD("zilloscope.motion", "Tap (%u)", unsigned(sensed.taps));
        }
        for (int i = 0; i < 3; i++)
          this->gravity_[i] += (a[i] - this->gravity_[i]) * kGravityWeight;
      } else {
        for (int i = 0; i < 3; i++)
          this->gravity_[i] = a[i];
        this->gravity_known_ = true;
      }
    }
    this->set_present_(present);
  }

  // The tap threshold: the setup assistant's (or the binding's calibration:), else the YAML's tap_threshold
  float threshold_() {
    ::zilloscope::Controller *controller = this->parent_->controller();
    if (controller != nullptr && this->extension_ == nullptr)  // the binding registers it: always a MotionExtension
      this->extension_ = static_cast<::zilloscope::MotionExtension *>(controller->extension("motion"));
    const float set = this->extension_ != nullptr ? this->extension_->tap_threshold() : NAN;
    return std::isfinite(set) ? set : this->tap_threshold_;
  }

  motion::MotionComponent *motion_{nullptr};
  ::zilloscope::MotionExtension *extension_{nullptr};
  float tap_threshold_{0.5f};
  float gravity_[3]{0, 0, 0};
  bool gravity_known_{false};
  uint32_t last_tap_ms_{0};
};

}  // namespace esphome::zilloscope_esphome

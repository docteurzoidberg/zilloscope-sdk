#pragma once
// Binding of the sound_level capability (__init__.py): a microphone's sound level from an ESPHome sensor, in dBFS.
#include <cmath>

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/log.h"

#include "../zilloscope/capability_esphome.h"

namespace esphome::zilloscope_esphome {

class SoundLevelBinding : public CapabilityBinding {
 public:
  SoundLevelBinding() : CapabilityBinding(::zilloscope::Capability::SOUND_LEVEL) {}
  void set_sensor(sensor::Sensor *sensor) { this->sensor_ = sensor; }
  void setup() override {
    this->sensor_->add_on_state_callback([this](float level) { this->update_(level); });
    this->update_(this->sensor_->has_state() ? this->sensor_->state : NAN);
  }
  void dump_config() override { ESP_LOGCONFIG("zilloscope.sound_level", "Capability sound_level: a sensor in dBFS"); }

 protected:
  // A value: present, and the level taken at the next step; NAN (unavailable, the microphone stopped): absent.
  void update_(float level) {
    const bool present = std::isfinite(level);
    if (present)
      this->sensed_().sound_level = level;
    this->set_present_(present);
  }
  sensor::Sensor *sensor_{nullptr};
};

}  // namespace esphome::zilloscope_esphome

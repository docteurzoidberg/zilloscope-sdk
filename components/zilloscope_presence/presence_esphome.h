#pragma once
// Binding of the presence capability (__init__.py): whether someone is there, from an ESPHome binary sensor.
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/core/log.h"

#include "../zilloscope/capability_esphome.h"

namespace esphome::zilloscope_esphome {

class PresenceBinding : public CapabilityBinding {
 public:
  PresenceBinding() : CapabilityBinding(::zilloscope::Capability::PRESENCE) {}
  void set_sensor(binary_sensor::BinarySensor *sensor) { this->sensor_ = sensor; }
  void setup() override {
    this->sensor_->add_on_state_callback([this](bool someone) { this->update_(true, someone); });
    this->update_(this->sensor_->has_state(), this->sensor_->has_state() && this->sensor_->state);
  }
  void dump_config() override { ESP_LOGCONFIG("zilloscope.presence", "Capability presence: a binary sensor"); }

 protected:
  // Present once the sensor has a state; someone there or not, taken at the next step
  void update_(bool known, bool someone) {
    this->sensed_().presence = someone;
    this->set_present_(known);
  }
  binary_sensor::BinarySensor *sensor_{nullptr};
};

}  // namespace esphome::zilloscope_esphome

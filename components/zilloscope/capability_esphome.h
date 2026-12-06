#pragma once
// Base of the capabilities' bindings (capabilities.h): one flat component per capability, zilloscope_<capability>, in
// the device's hardware YAML, which takes a generic ESPHome component (a sensor, ESPHome's motion component...) and
// tells the display whether the capability is present and what it senses. The chip behind the generic component is
// ESPHome's business: another light sensor, IMU or radar changes the hardware YAML, never the core. capability.py is
// the Python side. Optional: a diagnostic binary sensor that says whether the capability is present.
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif

#include "zilloscope_esphome.h"

namespace esphome::zilloscope_esphome {

class CapabilityBinding : public Component, public Parented<ZilloscopeComponent> {
 public:
  explicit CapabilityBinding(::zilloscope::Capability capability) : capability_(capability) {}
#ifdef USE_BINARY_SENSOR
  void set_present_sensor(binary_sensor::BinarySensor *sensor) { this->present_sensor_ = sensor; }
#endif
  // Before the display's component: the presence is known at its first step.
  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  void set_present_(bool present) {
    this->parent_->set_capability_present(this->capability_, present);
#ifdef USE_BINARY_SENSOR
    binary_sensor::BinarySensor *sensor = this->present_sensor_;
    if (sensor != nullptr && (!sensor->has_state() || sensor->state != present))
      sensor->publish_state(present);
#endif
  }
  // What the capability senses: written here, handed to the controller at the next step.
  ::zilloscope::Sensed &sensed_() { return this->parent_->sensed(); }

  ::zilloscope::Capability capability_;
#ifdef USE_BINARY_SENSOR
  binary_sensor::BinarySensor *present_sensor_{nullptr};
#endif
};

}  // namespace esphome::zilloscope_esphome

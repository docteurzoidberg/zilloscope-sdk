#pragma once
// Base of the capabilities' bindings (capabilities.h): one flat component per capability, zilloscope_<capability>, in
// the device's hardware YAML, which takes a generic ESPHome component (a sensor, ESPHome's motion component...) and
// tells the display whether the capability is present and what it senses. The chip behind the generic component is
// ESPHome's business: another light sensor, IMU or radar changes the hardware YAML, never the core. capability.py is
// the Python side. Optional: a diagnostic binary sensor that says whether the capability is present (an entity of
// the capability's extension, published through the display component).
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"

#include "zilloscope_esphome.h"

namespace esphome::zilloscope_esphome {

class CapabilityBinding : public Component, public Parented<ZilloscopeComponent> {
 public:
  explicit CapabilityBinding(::zilloscope::Capability capability) : capability_(capability) {}
  // Before the display's component: the presence is known at its first step.
  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  // The capability present or not: to the controller, and to the binding's present entity if the YAML declares it
  // (capability.py, PRESENT: an entity of the capability's extension).
  void set_present_(bool present) {
    this->parent_->set_capability_present(this->capability_, present);
    this->parent_->publish_extension(::zilloscope::kCapabilityNames[size_t(this->capability_)], "present",
                                     present ? "true" : "false");
  }
  // What the capability senses: written here, handed to the controller at the next step.
  ::zilloscope::Sensed &sensed_() { return this->parent_->sensed(); }

  ::zilloscope::Capability capability_;
};

}  // namespace esphome::zilloscope_esphome

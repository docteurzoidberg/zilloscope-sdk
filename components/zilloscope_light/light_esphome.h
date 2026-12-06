#pragma once
// Binding of the light capability (__init__.py): the illuminance of an ESPHome sensor, in lux.
#include <cmath>

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/log.h"

#include "../zilloscope/capability_esphome.h"

namespace esphome::zilloscope_esphome {

class LightBinding : public CapabilityBinding {
 public:
  LightBinding() : CapabilityBinding(::zilloscope::Capability::LIGHT) {}
  void set_sensor(sensor::Sensor *sensor) { this->sensor_ = sensor; }
  void setup() override {
    this->sensor_->add_on_state_callback([this](float lux) { this->update_(lux); });
    this->update_(this->sensor_->has_state() ? this->sensor_->state : NAN);
  }
  void dump_config() override { ESP_LOGCONFIG("zilloscope.light", "Capability light: a sensor in lux"); }

 protected:
  // A value: present, and the illuminance taken at the next step; NAN (unavailable, the sensor's timeout): absent.
  void update_(float lux) {
    const bool present = std::isfinite(lux) && lux >= 0;
    if (present)
      this->sensed_().lux = lux;
    this->set_present_(present);
  }
  sensor::Sensor *sensor_{nullptr};
};

}  // namespace esphome::zilloscope_esphome

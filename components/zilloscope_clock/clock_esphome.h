#pragma once
// Binding of the clock capability (__init__.py): a clock of its own (a time source of a chip), present once it has
// given the system a valid time.
#include "esphome/components/time/real_time_clock.h"
#include "esphome/core/log.h"

#include "../zilloscope/capability_esphome.h"

namespace esphome::zilloscope_esphome {

class ClockBinding : public CapabilityBinding {
 public:
  ClockBinding() : CapabilityBinding(::zilloscope::Capability::CLOCK) {}
  void set_time(time::RealTimeClock *time) { this->time_ = time; }
  void setup() override {
    this->set_present_(false);
    // Called when the clock sets the system time: never for a halted oscillator (its driver refuses to read it)
    this->time_->add_on_time_sync_callback([this] { this->set_present_(true); });
  }
  void dump_config() override { ESP_LOGCONFIG("zilloscope.clock", "Capability clock: a time source of its own"); }

 protected:
  time::RealTimeClock *time_{nullptr};
};

}  // namespace esphome::zilloscope_esphome

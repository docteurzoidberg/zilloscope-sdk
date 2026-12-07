#pragma once
// The mic capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is mic_esphome.h. Its setup assistant (mic_setup.h) measures the room's quiet and a loud noise: the
// extension then brings the level between them (Sensed::loudness, correct), for the effects that follow the sound.
#include "../zilloscope/extension.h"
#include "../zilloscope/params.h"
#include "mic_setup.h"

namespace zilloscope {

class Registry;

class MicExtension : public Extension {
 public:
  MicExtension() : Extension("mic") {}
  SetupProcedure *setup() override { return &procedure_; }
  void correct(Sensed &sensed) const override {
    sensed.loudness = loudness_of(sensed.sound_level, procedure_.floor(), procedure_.ceiling());
  }

 private:
  MicProcedure procedure_;
};

// Registers the extension's implementation under its name, "mic". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void mic_extension_register(Registry &registry);

}  // namespace zilloscope

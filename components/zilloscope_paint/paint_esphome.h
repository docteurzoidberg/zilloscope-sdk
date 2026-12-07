#pragma once
// ESPHome binding of the paint extension (__init__.py): its feature of the web channel (paint_feature.h), attached to
// the display's web channel at setup, after zilloscope_web's, and updated in ESPHome's loop.
#include "esphome/core/component.h"
#include "esphome/components/zilloscope/zilloscope_esphome.h"
#include "esphome/components/zilloscope_web/zilloscope_web_esphome.h"
#include "paint_feature.h"

namespace esphome {
namespace zilloscope_paint_esphome {

class ZilloscopePaintComponent : public Component {
 public:
  void set_parent(zilloscope_esphome::ZilloscopeComponent *parent) { this->parent_ = parent; }
  void set_web(zilloscope_web_esphome::ZilloscopeWebComponent *web) { this->web_ = web; }
  void setup() override;
  void loop() override { this->feature_.update(); }
  float get_setup_priority() const override { return setup_priority::LATE; }

 protected:
  zilloscope_esphome::ZilloscopeComponent *parent_{nullptr};
  zilloscope_web_esphome::ZilloscopeWebComponent *web_{nullptr};
  ::zilloscope::PaintFeature feature_;
};

}  // namespace zilloscope_paint_esphome
}  // namespace esphome

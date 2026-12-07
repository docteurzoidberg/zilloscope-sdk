#include "paint_esphome.h"

namespace esphome {
namespace zilloscope_paint_esphome {

void ZilloscopePaintComponent::setup() {
  auto *parent = this->parent_;
  this->feature_.attach(this->web_->api(), [parent] { return parent->controller(); }, this->web_->storage());
}

}  // namespace zilloscope_paint_esphome
}  // namespace esphome

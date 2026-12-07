#include "paint_extension.h"

#include <memory>
#include <utility>

namespace zilloscope {

void PaintExtension::on_control(const std::string &key, const std::string &value) {
  if (key == "clear_button")
    this->clear_ = true;
}

bool PaintExtension::on_service(const std::string &service, const ServiceArgs &args) {
  if (service == "paint_clear") {
    this->clear_ = true;
    return true;
  }
  if (service == "paint_show") {
    const auto name = args.find("name");
    this->show_ = true;
    this->show_name_ = name != args.end() ? name->second : std::string();
    return true;
  }
  return false;
}

bool PaintExtension::take_clear() { return std::exchange(this->clear_, false); }

bool PaintExtension::take_show(std::string &name) {
  if (!std::exchange(this->show_, false))
    return false;
  name = std::move(this->show_name_);
  this->show_name_.clear();
  return true;
}

void PaintExtension::set_image_count(size_t count) {
  if (this->image_count_ == long(count))
    return;
  this->image_count_ = long(count);
  this->publish("image_count_sensor", std::to_string(count));
}

void paint_extension_register(Registry &registry) {
  registry.extensions().add(PaintExtension::kName, [](const Params &, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<PaintExtension>();
  });
}

}  // namespace zilloscope

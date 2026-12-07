#pragma once
// The paint extension (components/zilloscope_paint/__init__.py): what Home Assistant asks of the paint mode's drawing.
// Its entities and services only take the requests: the paint feature of the web channel (paint_feature.h), which
// has the channel and the display's images, carries them out in the platform's loop (PaintFeature::update) and gives
// back the number of images.
#include <cstddef>
#include <string>

#include "../zilloscope/extension.h"
#include "../zilloscope/registry.h"

namespace zilloscope {

class PaintExtension : public Extension {
 public:
  static constexpr const char *kName = "paint";

  PaintExtension() : Extension(kName) {}

  // clear_button: the drawing cleared.
  void on_control(const std::string &key, const std::string &value) override;
  // paint_clear; paint_show(name): the newest image of that name the display keeps, drawn and shown.
  bool on_service(const std::string &service, const ServiceArgs &args) override;

  // What was asked since the last call, for the paint feature: a clear, and an image to show (the last one asked).
  bool take_clear();
  bool take_show(std::string &name);
  // The number of images the display keeps, published when it changes (image_count_sensor).
  void set_image_count(size_t count);

 private:
  bool clear_{false};
  bool show_{false};
  std::string show_name_;
  long image_count_{-1};
};

void paint_extension_register(Registry &registry);

}  // namespace zilloscope

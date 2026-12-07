#pragma once
// The "paint" mode: shows a drawing that the display keeps (PLAN-WEB, decision 11), drawn by the web page's batches
// (paint.h) through the paint feature of the web channel (paint_feature.h), or replaced by Home Assistant through the
// paint extension (paint_extension.h). The drawing is made at the display's size on first use and stays while other
// modes are shown, until the display restarts. Its mode platform, zilloscope_mode_paint, needs the extension.
//
// Not mirrored (Mode::mirrored): the batches go to the device only, a mirror cannot know the drawing. Determinism
// holds on the device: batches are drawn between steps, and a step shows every batch received before it.
#include <cstddef>
#include <cstdint>
#include <memory>

#include "../zilloscope/mode.h"
#include "../zilloscope/registry.h"

namespace zilloscope {

class PaintMode : public Mode {
 public:
  const char *type() const override { return "paint"; }
  bool mirrored() const override { return false; }
  void render(Canvas &canvas, const ModeContext &ctx) override;

  // Draws a batch on the drawing (width x height, made if needed): false, and nothing drawn, if refused.
  bool draw(const uint8_t *ops, size_t length, uint16_t width, uint16_t height);
  // The drawing replaced by an image (width x height RGB bytes, rows from the top), or cleared (black): the paint
  // extension's requests (paint_extension.h).
  void load(const uint8_t *pixels, uint16_t width, uint16_t height);
  void clear(uint16_t width, uint16_t height);
  // The drawing, or nullptr while nothing was drawn (black).
  const Canvas *drawing() const { return this->drawing_.get(); }

 private:
  std::unique_ptr<Canvas> drawing_;
};

void zilloscope_mode_paint_register(Registry &registry);

}  // namespace zilloscope

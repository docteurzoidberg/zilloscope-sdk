#include "paint_feature.h"

#ifdef ZILLOSCOPE_PAINT_FEATURE
#include <utility>

#include "paint_extension.h"
#include "paint_mode.h"

namespace zilloscope {

bool PaintFeature::attach(WebApi &api, std::function<Controller *()> controller, StorageFeature *storage) {
  this->api_ = &api;
  this->controller_ = std::move(controller);
  this->storage_ = storage;
  return api.add_feature("paint", web_protocol::paint::kFirst, web_protocol::paint::kLast,
                         [this](const WebRequest &request, const uint8_t *payload, size_t length) {
                           return this->handle_(request, payload, length);
                         });
}

PaintMode *PaintFeature::mode_(Controller *controller) const {
  Mode *mode = controller != nullptr ? controller->find_mode_of_type("paint") : nullptr;
  return static_cast<PaintMode *>(mode);  // its type() is "paint"
}

std::vector<uint8_t> PaintFeature::canvas_message_(const PaintMode *mode) const {
  // Built in place: the drawing copied once, into the message
  const uint16_t width = this->api_->width(), height = this->api_->height();
  const size_t pixels = size_t(width) * height * 3;
  auto message = WebApi::begin_message(kCanvas, 4 + pixels);
  ByteWriter(message).u16(width).u16(height);
  const Canvas *drawing = mode->drawing();
  if (drawing != nullptr && drawing->width() == width && drawing->height() == height)
    message.insert(message.end(), drawing->data(), drawing->data() + pixels);
  else
    message.resize(message.size() + pixels, 0);
  return message;
}

ErrorCode PaintFeature::handle_(const WebRequest &request, const uint8_t *payload, size_t length) {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  PaintMode *paint = this->mode_(c);
  if (paint == nullptr)
    return ErrorCode::REFUSED;
  if (request.type == kOps) {
    if (length < 2 || !paint->draw(payload + 2, length - 2, this->api_->width(), this->api_->height()))
      return ErrorCode::REFUSED;
    if (c->mode() != paint->name())
      c->call("mode", {{"name", paint->name()}});
    this->api_->reply(request, WebApi::message(kAck, payload, 2));
    this->api_->broadcast(WebApi::message(kDrawn, payload + 2, length - 2), request.client);
    return ErrorCode::NONE;
  }
  if (request.type == kCanvasRequest) {
    this->api_->reply(request, this->canvas_message_(paint));
    return ErrorCode::NONE;
  }
  return ErrorCode::REFUSED;  // ACK, CANVAS and DRAWN go to the clients only
}

void PaintFeature::replaced_(Controller *controller, PaintMode *mode) {
  if (controller->mode() != mode->name())
    controller->call("mode", {{"name", mode->name()}});
  if (this->api_->has_clients())
    this->api_->broadcast(this->canvas_message_(mode));
}

void PaintFeature::update() {
  if (this->api_ == nullptr || !this->controller_)
    return;
  Controller *c = this->controller_();
  auto *extension = c != nullptr ? static_cast<PaintExtension *>(c->extension(PaintExtension::kName)) : nullptr;
  if (extension == nullptr)
    return;
  PaintMode *paint = this->mode_(c);
  const uint16_t width = this->api_->width(), height = this->api_->height();
  if (extension->take_clear() && paint != nullptr) {
    paint->clear(width, height);
    this->replaced_(c, paint);
  }
  std::string name;
  if (extension->take_show(name) && paint != nullptr && this->storage_ != nullptr) {
    // Read now, or later from a memory card: the controller and the mode are found again then
    const auto controller = this->controller_;
    this->storage_->read_named(name, [this, controller, width, height](const uint8_t *pixels) {
      Controller *c = controller();
      PaintMode *paint = this->mode_(c);
      if (pixels == nullptr || paint == nullptr)
        return;
      paint->load(pixels, width, height);
      this->replaced_(c, paint);
    });
  }
  const uint32_t revision = this->storage_ != nullptr ? this->storage_->revision() : 0;
  if (!this->counted_ || revision != this->storage_revision_) {
    extension->set_image_count(this->storage_ != nullptr ? this->storage_->image_count() : 0);
    this->storage_revision_ = revision;
    this->counted_ = true;
  }
}

}  // namespace zilloscope
#endif

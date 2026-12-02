#include "paint_feature.h"

#ifdef ZILLOSCOPE_PAINT_FEATURE
#include "paint_mode.h"

namespace zilloscope {

bool PaintFeature::attach(WebApi &api, std::function<Controller *()> controller) {
  WebApi *channel = &api;
  return api.add_feature(
      "paint", web_protocol::paint::kFirst, web_protocol::paint::kLast,
      [channel, controller](const WebRequest &request, const uint8_t *payload, size_t length) -> ErrorCode {
        Controller *c = controller ? controller() : nullptr;
        Mode *mode = c != nullptr ? c->find_mode_of_type("paint") : nullptr;
        if (mode == nullptr)
          return ErrorCode::REFUSED;
        auto *paint = static_cast<PaintMode *>(mode);  // its type() is "paint"
        if (request.type == kOps) {
          if (length < 2 || !paint->draw(payload + 2, length - 2, channel->width(), channel->height()))
            return ErrorCode::REFUSED;
          if (c->mode() != mode->name())
            c->call("mode", {{"name", mode->name()}});
          channel->reply(request, WebApi::message(kAck, payload, 2));
          channel->broadcast(WebApi::message(kDrawn, payload + 2, length - 2), request.client);
          return ErrorCode::NONE;
        }
        if (request.type == kCanvasRequest) {
          // Built in place: the drawing copied once, into the message
          const uint16_t width = channel->width(), height = channel->height();
          const size_t pixels = size_t(width) * height * 3;
          auto message = WebApi::begin_message(kCanvas, 4 + pixels);
          ByteWriter(message).u16(width).u16(height);
          const Canvas *drawing = paint->drawing();
          if (drawing != nullptr && drawing->width() == width && drawing->height() == height)
            message.insert(message.end(), drawing->data(), drawing->data() + pixels);
          else
            message.resize(message.size() + pixels, 0);
          channel->reply(request, std::move(message));
          return ErrorCode::NONE;
        }
        return ErrorCode::REFUSED;  // ACK, CANVAS and DRAWN go to the clients only
      });
}

}  // namespace zilloscope
#endif

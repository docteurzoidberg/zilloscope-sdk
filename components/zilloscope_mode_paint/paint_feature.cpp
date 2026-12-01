#include "paint_feature.h"

#ifdef ZILLOSCOPE_PAINT_FEATURE
#include <cstring>

#include "paint_mode.h"

namespace zilloscope {

bool PaintFeature::attach(WebApi &api, std::function<Controller *()> controller) {
  WebApi *channel = &api;
  return api.add_feature(
      "paint", kOps, kDrawn,
      [channel, controller](WebClient client, uint8_t type, const uint8_t *payload, size_t length) -> bool {
        Controller *c = controller ? controller() : nullptr;
        Mode *mode = c != nullptr ? c->find_mode_of_type("paint") : nullptr;
        if (mode == nullptr)
          return false;
        auto *paint = static_cast<PaintMode *>(mode);  // its type() is "paint"
        if (type == kOps) {
          if (length < 2 || !paint->draw(payload + 2, length - 2, channel->width(), channel->height()))
            return false;
          if (c->mode() != mode->name())
            c->call("mode", {{"name", mode->name()}});
          channel->send(client, WebApi::message(kAck, payload, 2));
          channel->broadcast(WebApi::message(kDrawn, payload + 2, length - 2), client);
          return true;
        }
        if (type == kCanvasRequest) {
          const uint16_t width = channel->width(), height = channel->height();
          const size_t pixels = size_t(width) * height * 3;
          std::vector<uint8_t> canvas(4 + pixels, 0);
          canvas[0] = uint8_t(width);
          canvas[1] = uint8_t(width >> 8);
          canvas[2] = uint8_t(height);
          canvas[3] = uint8_t(height >> 8);
          const Canvas *drawing = paint->drawing();
          if (drawing != nullptr && drawing->width() == width && drawing->height() == height)
            std::memcpy(canvas.data() + 4, drawing->data(), pixels);
          channel->send(client, WebApi::message(kCanvas, canvas.data(), canvas.size()));
          return true;
        }
        return false;  // ACK, CANVAS and DRAWN go to the clients only
      });
}

}  // namespace zilloscope
#endif

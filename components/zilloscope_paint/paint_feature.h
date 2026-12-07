#pragma once
// The "paint" feature of the web channel (zilloscope_web/protocol.h): what the page sends to draw on the paint mode
// (paint_mode.h). Compiled only with the web channel (in ESPHome, when zilloscope_web is loaded).
//
// Message types, from 16 (payloads little endian):
//   OPS             16  client -> device: seq u16, then a batch (zilloscope_paint/paint.h). Drawn at once on the
//                       paint mode's drawing, the display switched to the paint mode if it shows another one; answered
//                       by ACK (the page keeps one batch in flight), sent to the other clients as DRAWN. A refused batch
//                       is answered by ERROR REFUSED (protocol.h): the page asks for the canvas again.
//   ACK             17  device -> client: the batch's seq u16
//   CANVAS_REQUEST  18  client -> device: no payload
//   CANVAS          19  device -> client: width u16, height u16, then width x height RGB bytes (rows from the top)
//   DRAWN           20  device -> the other clients: a batch another client drew
// Every browser shows the same drawing: it asks for the canvas when it connects, then draws its own batches and the
// DRAWN ones (HTTP fallback clients, without a connection, ask for the canvas again instead). When Home Assistant
// replaces the drawing (the paint extension: an image shown, the drawing cleared), every client gets CANVAS.
#if __has_include("../zilloscope_web/protocol.h")
#define ZILLOSCOPE_PAINT_FEATURE 1
#include <cstdint>
#include <functional>
#include <string>

#include "../zilloscope/controller.h"
#include "../zilloscope_web/protocol.h"
#include "../zilloscope_web/storage_feature.h"

namespace zilloscope {

class PaintMode;

class PaintFeature {
 public:
  static constexpr uint8_t kOps = web_protocol::paint::kOps, kAck = web_protocol::paint::kAck,
                           kCanvasRequest = web_protocol::paint::kCanvasRequest, kCanvas = web_protocol::paint::kCanvas,
                           kDrawn = web_protocol::paint::kDrawn;  // protocol.json

  // Adds the feature to the channel. The controller may come later (the device makes it after the web server
  // starts): until then, and without a paint mode, the feature's messages are refused. `storage`: the display's
  // images (the web channel's storage feature), for the paint extension's paint_show and image count; none: no
  // image to show, a count of 0.
  bool attach(WebApi &api, std::function<Controller *()> controller, StorageFeature *storage = nullptr);
  // In the platform's loop, after the controller's tick: carries out what the paint extension was asked (a clear, an
  // image to show: the display switched to the paint mode) and gives it the number of images when it changed.
  void update();

 private:
  ErrorCode handle_(const WebRequest &request, const uint8_t *payload, size_t length);
  PaintMode *mode_(Controller *controller) const;
  // The drawing as a CANVAS message, the display's size
  std::vector<uint8_t> canvas_message_(const PaintMode *mode) const;
  // The drawing replaced: shown, and sent to every client
  void replaced_(Controller *controller, PaintMode *mode);

  WebApi *api_{nullptr};
  std::function<Controller *()> controller_;
  StorageFeature *storage_{nullptr};
  uint32_t storage_revision_{0};
  bool counted_{false};
};

}  // namespace zilloscope
#endif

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
// DRAWN ones (HTTP fallback clients, without a connection, ask for the canvas again instead).
#if __has_include("../zilloscope_web/protocol.h")
#define ZILLOSCOPE_PAINT_FEATURE 1
#include <cstdint>
#include <functional>

#include "../zilloscope/controller.h"
#include "../zilloscope_web/protocol.h"

namespace zilloscope {

class PaintFeature {
 public:
  static constexpr uint8_t kOps = web_protocol::paint::kOps, kAck = web_protocol::paint::kAck,
                           kCanvasRequest = web_protocol::paint::kCanvasRequest, kCanvas = web_protocol::paint::kCanvas,
                           kDrawn = web_protocol::paint::kDrawn;  // protocol.json

  // Adds the feature to the channel. The controller may come later (the device makes it after the web server
  // starts): until then, and without a paint mode, the feature's messages are refused.
  static bool attach(WebApi &api, std::function<Controller *()> controller);
};

}  // namespace zilloscope
#endif

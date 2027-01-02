#pragma once
// An address of the display's web server that an extension answers: POST /zilloscope/<name>. Declared by the component
// (registry.py, register_extension, routes=), which makes it part of the displays that have the extension and of no other;
// its implementation gives what answers it (Extension::web_route). The device (zilloscope_web_esphome.cpp) and the
// simulator (sim/port/sim.cpp, web/simulator/server/web.ts) serve the same ones.
//
// The server has already refused the pages of other sites (403), a request without web_server's password (the device) and
// a body without a content type or from a form (400): a route checks none of it. POST only: any page may send a GET.
//
// On the server's task, not in the display's loop: a route touches nothing of its extension that the loop uses, unless
// it asks the loop or is made for both. One request at a time.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zilloscope {

struct WebAnswer {
  int status{200};  // or 400, 403, 404, 409, 422, 500: ESPHome's server turns any other into 500
  const char *type{"application/json"};  // a constant: kept as it is
  std::string body;
  bool pieces{false};  // the bytes come by read() instead of the body
};

class WebRoute {
 public:
  virtual ~WebRoute() = default;
  // A request: begin with its body's length, its bytes as they come, then finish. A begin forgets a request that was cut.
  virtual void begin(size_t total) = 0;
  virtual void receive(const uint8_t *data, size_t length) = 0;
  virtual WebAnswer finish() = 0;
  // After an answer by pieces: the next bytes, none at the end. False: the answer cannot be whole, the client sees it
  // cut. The device pauses after each piece, so that the display draws meanwhile: 8 KB at most.
  virtual bool read(std::vector<uint8_t> &piece) {
    piece.clear();
    return true;
  }
  // Whether the body may come as fast as the network brings it. By default the device slows it down: at full speed, the
  // network takes the processor from the display's loop.
  virtual bool full_speed() const { return false; }
};

// The routes of a display: the name of each, and the extension that declares it (registry.py, extension_routes).
struct WebRouteEntry {
  std::string name, extension;
};
using WebRoutes = std::vector<WebRouteEntry>;

}  // namespace zilloscope

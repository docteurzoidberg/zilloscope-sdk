// Native tests of the paint extension (components/zilloscope_paint): its mode and its feature on the web channel
// (drawing switches to the mode, the drawing stays between two passes, every client gets the same state: ACK to the
// sender, DRAWN to the others, CANVAS on request; refused batches change nothing; a mirror knows it cannot show the
// frame), and Home Assistant's requests (an image shown by its name, the drawing cleared, the number of images).
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../components/zilloscope_paint/paint_extension.h"
#include "../components/zilloscope_paint/paint_feature.h"
#include "../components/zilloscope_paint/paint_mode.h"
#include "../components/zilloscope_paint/paint.h"
#include "test_project.h"
#include "web_vectors.h"

using zilloscope::Controller;
using zilloscope::ControllerConfig;
using zilloscope::PaintFeature;
using zilloscope::Registry;
using zilloscope::Rgb;
using zilloscope::WebApi;
using zilloscope::WebClient;
namespace paint = zilloscope::paint;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

using Bytes = std::vector<uint8_t>;
uint16_t g_width = 35, g_height = 25;

ControllerConfig make_config() {
  ControllerConfig c;
  c.width = g_width;
  c.height = g_height;
  c.default_mode = "time";
  c.splash = false;
  c.waiting_min_ms = 0;
  return c;
}

void register_all(Registry &registry) {
  zilloscope_test::register_all(registry);
  zilloscope::zilloscope_mode_paint_register(registry);
  zilloscope::paint_extension_register(registry);
}

void configure(Controller &controller) {
  zilloscope_test::configure(controller);
  controller.add_mode("drawing", "paint", {});
  controller.add_extension("paint");
}

// A device: controller with the test project, a paint mode named "drawing" and the paint extension, its web channel
// with the paint and storage features (images in memory, kept before the channel starts), what it sent.
struct Device {
  ControllerConfig config{make_config()};
  Registry registry;
  Controller controller{(register_all(registry), config), registry};
  WebApi api{g_width, g_height};
  zilloscope::MemoryImageStore store{1 << 20};
  zilloscope::StorageFeature storage;
  PaintFeature feature;
  struct Sent {
    WebClient to, except;
    Bytes data;
  };
  std::vector<Sent> sent;
  uint32_t step{1000000};
  bool started{true};

  Device() {
    configure(controller);
    controller.setup();
    controller.set_time(zilloscope_test::noon());
    api.set_sender([this](WebClient to, WebClient except, Bytes &&message) {
      sent.push_back({to, except, std::move(message)});
    });
    feature.attach(api, [this] { return started ? &controller : nullptr; }, &storage);
    tick(3);
  }
  // The channel's storage, after the images kept (keep())
  void start_storage() { storage.attach(api, &store); }
  void keep(const std::string &id, const std::string &name, uint32_t saved, const zilloscope::Canvas &image) {
    const size_t length = size_t(image.width()) * image.height() * 3;
    store.begin(zilloscope::StoredImageInfo{id, name, saved}, length);
    store.append(image.data(), length);
    store.commit();
  }
  void tick(uint32_t steps = 1) {
    for (uint32_t i = 0; i < steps; i++)
      controller.tick(++step);
  }
  void handle(WebClient client, uint8_t type, const Bytes &payload) {
    sent.clear();
    const Bytes message = WebApi::message(type, payload.data(), payload.size());
    api.handle(client, message.data(), message.size());
  }
  // OPS with a sequence number.
  void draw(WebClient client, uint16_t seq, const paint::Writer &writer) {
    Bytes payload = {uint8_t(seq), uint8_t(seq >> 8)};
    payload.insert(payload.end(), writer.bytes().begin(), writer.bytes().end());
    handle(client, PaintFeature::kOps, payload);
  }
  bool frame_equals(const zilloscope::Canvas &canvas) const {
    return std::memcmp(controller.frame().data(), canvas.data(), size_t(g_width) * g_height * 3) == 0;
  }
};

paint::Writer stroke(Rgb color, std::vector<paint::Writer::Point> points, uint8_t size = 2) {
  paint::Writer writer;
  writer.stroke(size, color, points);
  return writer;
}

void test_draw_and_switch() {
  Device d;
  check(d.controller.mode() == "time", "draw: starts in the default mode");
  const auto writer = stroke(Rgb(255, 0, 0), {{1, 1}, {20, 10}, {g_width - 2, g_height - 2}});
  d.draw(4, 0x0102, writer);
  check(d.sent.size() == 2, "draw: two messages sent, " + std::to_string(d.sent.size()));
  if (d.sent.size() == 2) {
    check(d.sent[0].to == 4 && d.sent[0].data == WebApi::message(PaintFeature::kAck, Bytes{2, 1}.data(), 2),
          "draw: ACK with the sequence number, to the sender");
    check(d.sent[1].to == zilloscope::kBroadcast && d.sent[1].except == 4 &&
              d.sent[1].data == WebApi::message(PaintFeature::kDrawn, writer.bytes().data(), writer.bytes().size()),
          "draw: DRAWN with the batch, to the others");
  }
  d.tick();
  check(d.controller.mode() == "drawing", "draw: the display switched to the paint mode");
  zilloscope::Canvas expected(g_width, g_height);
  paint::apply(expected, writer.bytes().data(), writer.bytes().size());
  check(d.frame_equals(expected), "draw: the frame is the drawing");
}

void test_same_state_everywhere() {
  constexpr size_t kHead = zilloscope::kWebHeader;
  Device d;
  const auto a = stroke(Rgb(0, 255, 0), {{2, 2}, {12, 20}});
  const auto b = stroke(Rgb(0, 0, 255), {{30, 3}, {5, 15}}, 3);
  d.draw(1, 1, a);
  // A second browser draws what the first sent it (DRAWN), then its own batch.
  zilloscope::Canvas second(g_width, g_height);
  paint::apply(second, d.sent[1].data.data() + kHead, d.sent[1].data.size() - kHead);
  d.draw(2, 1, b);
  paint::apply(second, b.bytes().data(), b.bytes().size());
  // The first browser gets b as DRAWN.
  zilloscope::Canvas first(g_width, g_height);
  paint::apply(first, a.bytes().data(), a.bytes().size());
  paint::apply(first, d.sent[1].data.data() + kHead, d.sent[1].data.size() - kHead);
  // A third one connects and asks for the canvas.
  d.handle(3, PaintFeature::kCanvasRequest, {});
  check(d.sent.size() == 1 && d.sent[0].to == 3, "canvas: answered to the asker only");
  const Bytes &canvas = d.sent[0].data;
  const size_t pixels = size_t(g_width) * g_height * 3;
  check(canvas.size() == 3 + 4 + pixels && canvas[3] == uint8_t(g_width) && canvas[4] == uint8_t(g_width >> 8) &&
            canvas[5] == uint8_t(g_height) && canvas[6] == uint8_t(g_height >> 8),
        "canvas: size header");
  d.tick();
  check(d.frame_equals(first) && d.frame_equals(second), "same state: both browsers show the display's frame");
  check(canvas.size() == 7 + pixels && std::memcmp(canvas.data() + 7, d.controller.frame().data(), pixels) == 0,
        "same state: the third browser's canvas is the display's frame");
}

void test_kept_between_passes() {
  Device d;
  d.draw(1, 1, stroke(Rgb(200, 100, 0), {{3, 3}, {g_width - 4, 3}}));
  d.tick();
  const uint32_t drawn = zilloscope_test::frame_hash(d.controller.frame());
  d.controller.call("mode", {{"name", "time"}});
  d.tick(2);
  check(d.controller.mode() == "time" && zilloscope_test::frame_hash(d.controller.frame()) != drawn,
        "kept: another mode shows something else");
  d.draw(1, 2, stroke(Rgb(0, 100, 200), {{3, 6}}));  // drawing from another mode comes back to the paint mode
  d.tick();
  zilloscope::Canvas expected(g_width, g_height);
  const auto first = stroke(Rgb(200, 100, 0), {{3, 3}, {g_width - 4, 3}}), second = stroke(Rgb(0, 100, 200), {{3, 6}});
  paint::apply(expected, first.bytes().data(), first.bytes().size());
  paint::apply(expected, second.bytes().data(), second.bytes().size());
  check(d.controller.mode() == "drawing" && d.frame_equals(expected), "kept: the drawing is still there");
}

void test_cut_batches() {
  Device whole, cut;
  const std::vector<paint::Writer::Point> points = {{1, 2}, {9, 20}, {30, 4}, {17, 13}, {2, 22}};
  whole.draw(1, 1, stroke(Rgb(9, 99, 199), points, 4));
  for (size_t i = 1; i < points.size(); i++)
    cut.draw(1, uint16_t(i), stroke(Rgb(9, 99, 199), {points[i - 1], points[i]}, 4));
  whole.tick();
  cut.tick();
  check(zilloscope_test::frame_hash(whole.controller.frame()) == zilloscope_test::frame_hash(cut.controller.frame()),
        "cut: the same frame whatever the batches");
}

// A page that connects before anything was drawn: a black canvas of the display's size, built whole.
void test_canvas_before_drawing() {
  Device d;
  d.handle(2, PaintFeature::kCanvasRequest, {});
  const size_t pixels = size_t(g_width) * g_height * 3;
  check(d.sent.size() == 1 && d.sent[0].to == 2 && d.sent[0].data.size() == zilloscope::kWebHeader + 4 + pixels &&
            d.sent[0].data[1] == PaintFeature::kCanvas,
        "canvas before drawing: the whole size");
  bool black = !d.sent.empty();
  for (size_t i = zilloscope::kWebHeader + 4; black && i < d.sent[0].data.size(); i++)
    black = d.sent[0].data[i] == 0;
  check(black, "canvas before drawing: black");
}

void test_refused() {
  Device d;
  d.draw(1, 1, stroke(Rgb(255, 255, 255), {{5, 5}, {10, 10}}));
  d.tick();
  const uint32_t before = zilloscope_test::frame_hash(d.controller.frame());
  const Bytes refused = {zilloscope::kWebProtocolVersion, uint8_t(zilloscope::MessageType::ERROR), 0,
                         uint8_t(zilloscope::ErrorCode::REFUSED), PaintFeature::kOps};
  d.handle(1, PaintFeature::kOps, {1, 0, 2, 0, 255, 0, 0, 1, 0, 1, 0, 1});  // brush 0
  check(d.sent.size() == 1 && d.sent[0].data == refused, "refused: invalid batch answered ERROR, no ACK nor DRAWN");
  d.handle(1, PaintFeature::kOps, {1});
  check(d.sent.size() == 1 && d.sent[0].data == refused, "refused: no sequence number");
  d.handle(1, PaintFeature::kAck, {1, 0});
  check(d.sent.size() == 1 && d.sent[0].data[4] == PaintFeature::kAck, "refused: ACK comes from the device only");
  d.tick();
  check(zilloscope_test::frame_hash(d.controller.frame()) == before, "refused: the drawing did not change");

  Device early;
  early.started = false;
  early.draw(1, 1, stroke(Rgb(255, 0, 0), {{1, 1}}));
  check(early.sent.size() == 1 && early.sent[0].data == refused, "refused: before the controller exists");

  // A display without a paint mode refuses the feature's messages.
  WebApi api{g_width, g_height};
  Registry registry;
  zilloscope_test::register_all(registry);
  ControllerConfig config = make_config();
  Controller plain(config, registry);
  zilloscope_test::configure(plain);
  plain.setup();
  Bytes answer;
  api.set_sender([&](WebClient, WebClient, Bytes &&message) { answer = std::move(message); });
  PaintFeature feature;
  feature.attach(api, [&] { return &plain; });
  const Bytes message = WebApi::message(PaintFeature::kCanvasRequest);
  api.handle(1, message.data(), message.size());
  check(answer == Bytes{zilloscope::kWebProtocolVersion, uint8_t(zilloscope::MessageType::ERROR), 0,
                        uint8_t(zilloscope::ErrorCode::REFUSED), PaintFeature::kCanvasRequest},
        "refused: no paint mode");
}

void test_mirror() {
  Device d;
  Registry registry;
  register_all(registry);
  ControllerConfig config = make_config();
  Controller mirror(config, registry);
  configure(mirror);
  mirror.setup();
  mirror.set_mirror_mode();
  auto follow = [&] {
    d.tick();
    mirror.set_time(zilloscope_test::noon());
    mirror.mirror(d.controller.display_state(), d.controller.notification_text());
    mirror.tick(d.step);
  };
  follow();
  check(mirror.frame_known(), "mirror: the clock mode is known");
  d.draw(1, 1, stroke(Rgb(255, 0, 0), {{1, 1}, {20, 20}}));
  follow();
  follow();
  check(d.controller.mode() == "drawing" && mirror.mode() == "drawing" && !mirror.frame_known(),
        "mirror: the paint mode's frame is not known");
  check(d.controller.frame_known(), "mirror: the device knows its own frame");
  d.controller.call("mode", {{"name", "time"}});
  follow();
  follow();
  check(mirror.mode() == "time" && mirror.frame_known(), "mirror: known again after the paint mode");
}

// Home Assistant's requests (paint_extension.h), carried out by the feature in the platform's loop: an image shown by
// its name (the newest of that name, of the display's size), the drawing cleared by the service or the button, the
// number of images published when it changes.
void test_extension() {
  Device d;
  zilloscope::Canvas sun(g_width, g_height), newer(g_width, g_height), other(g_width / 2, g_height);
  sun.clear(Rgb(250, 200, 0));
  newer.clear(Rgb(0, 30, 250));
  d.keep("a1", "sun", 100, sun);
  d.keep("a2", "sun", 200, newer);
  d.keep("a3", "small", 300, other);  // another size of the display
  d.start_storage();
  std::map<std::string, std::string> published;
  int counts = 0;
  d.controller.set_extension_publisher([&](const std::string &extension, const std::string &key,
                                           const std::string &value) {
    published[extension + "." + key] = value;
    counts += key == "image_count_sensor";
  });
  d.feature.update();
  check(published["paint.image_count_sensor"] == "3", "extension: the images counted, of every size");
  d.feature.update();
  check(counts == 1, "extension: the count published once while it does not change");

  d.handle(5, PaintFeature::kCanvasRequest, {});  // a page there
  d.sent.clear();
  check(d.controller.extension_service("paint", "paint_show", {{"name", "sun"}}), "extension: paint_show taken");
  d.feature.update();
  d.tick();
  check(d.controller.mode() == "drawing" && d.frame_equals(newer), "extension: the newest image of that name shown");
  check(d.sent.size() == 1 && d.sent[0].to == zilloscope::kBroadcast && d.sent[0].data[1] == PaintFeature::kCanvas &&
            std::memcmp(d.sent[0].data.data() + zilloscope::kWebHeader + 4, newer.data(),
                        size_t(g_width) * g_height * 3) == 0,
        "extension: the new drawing sent to every page as CANVAS");

  d.controller.call("mode", {{"name", "time"}});
  d.tick();
  d.sent.clear();
  d.controller.extension_service("paint", "paint_show", {{"name", "small"}});
  d.controller.extension_service("paint", "paint_show", {{"name", "nothing"}});
  d.feature.update();
  d.tick();
  check(d.controller.mode() == "time" && d.sent.empty(), "extension: no image of that name and size, nothing shown");

  check(d.controller.extension_control("paint", "clear_button", "press"), "extension: clear_button taken");
  d.feature.update();
  d.tick();
  check(d.controller.mode() == "drawing" && d.frame_equals(zilloscope::Canvas(g_width, g_height)),
        "extension: the button clears the drawing, shown");
  d.draw(5, 1, stroke(Rgb(255, 0, 0), {{1, 1}, {9, 9}}));
  d.controller.extension_service("paint", "paint_clear", {});
  d.feature.update();
  d.tick();
  check(d.frame_equals(zilloscope::Canvas(g_width, g_height)), "extension: paint_clear clears the drawing");
  check(!d.controller.extension_service("paint", "paint_other", {}), "extension: not one of its services");

  // A deletion through the storage feature: counted again
  Bytes id = {2, 'a', '1'};
  d.handle(5, zilloscope::StorageFeature::kDelete, id);
  d.feature.update();
  check(published["paint.image_count_sensor"] == "2" && counts == 2, "extension: the count follows a deletion");

  // Without storage: no image to show, a count of 0
  Device bare;
  std::string count;
  bare.controller.set_extension_publisher([&](const std::string &, const std::string &key, const std::string &value) {
    if (key == "image_count_sensor")
      count = value;
  });
  bare.feature.update();
  bare.controller.extension_service("paint", "paint_show", {{"name", "sun"}});
  bare.feature.update();
  bare.tick();
  check(count == "0" && bare.controller.mode() == "time", "extension: without storage, nothing to show");
}

// CANVAS as tests/web-channel/vectors.txt has it, the page and the relay reading the same bytes: the answer of a
// 2 x 1 channel to its CANVAS_REQUEST (the drawing, of the controller's size, does not fit it: black).
void test_vectors(const zilloscope_test::WebVectors &v) {
  Device d;
  WebApi small{2, 1};
  Bytes answer;
  small.set_sender([&](WebClient, WebClient, Bytes &&message) { answer = std::move(message); });
  PaintFeature feature;
  feature.attach(small, [&] { return &d.controller; });
  small.handle(1, v["canvas_request"].data(), v["canvas_request"].size());
  check(answer == v["canvas"], "vectors: canvas_request answered by canvas");
  // OPS: ACK to its sender, DRAWN to the others
  d.sent.clear();
  d.api.handle(1, v["ops"].data(), v["ops"].size());
  check(d.sent.size() == 2 && d.sent[0].to == 1 && d.sent[0].data == v["ack"], "vectors: ops answered by ack");
  check(d.sent.size() == 2 && d.sent[1].to == zilloscope::kBroadcast && d.sent[1].except == 1 &&
            d.sent[1].data == v["drawn"],
        "vectors: ops sent to the others as drawn");
}

}  // namespace

int main(int argc, char **argv) {
  const zilloscope_test::WebVectors vectors(argc, argv);
  const uint16_t sizes[][2] = {{35, 25}, {192, 64}};
  for (const auto &size : sizes) {
    g_width = size[0];
    g_height = size[1];
    const int before = g_failures;
    test_draw_and_switch();
    test_same_state_everywhere();
    test_kept_between_passes();
    test_cut_batches();
    test_canvas_before_drawing();
    test_refused();
    test_mirror();
    test_extension();
    std::printf("paint mode, %d x %d: %d failure(s)\n", g_width, g_height, g_failures - before);
  }
  const int before = g_failures;
  test_vectors(vectors);
  std::printf("paint mode, shared messages: %d failure(s)\n", g_failures - before);
  return g_failures == 0 ? 0 : 1;
}

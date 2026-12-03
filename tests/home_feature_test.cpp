// Native tests of the web channel's home feature (components/zilloscope_web/home_feature.h): INFO and STATE on
// request, services called as Home Assistant calls them, power and brightness through the platform's hooks or the
// controller, STATE sent to every client when it changes and once only, refused messages.
#include <cstdio>
#include <string>
#include <vector>

#include "../components/zilloscope_web/home_feature.h"
#include "test_project.h"
#include "web_vectors.h"

using zilloscope::Controller;
using zilloscope::ControllerConfig;
using zilloscope::HomeFeature;
using zilloscope::Registry;
using zilloscope::WebApi;
using zilloscope::WebClient;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

using Bytes = std::vector<uint8_t>;

ControllerConfig make_config() {
  ControllerConfig c;
  c.project = "test";
  c.fingerprint = "0123abcd";
  c.width = 35;
  c.height = 25;
  c.default_mode = "time";
  c.splash = false;
  c.waiting_min_ms = 0;
  return c;
}

// A device: controller with the test project, its web channel with the home feature, what it sent.
struct Device {
  ControllerConfig config{make_config()};
  Registry registry;
  Controller controller{(zilloscope_test::register_all(registry), config), registry};
  WebApi api{35, 25};
  HomeFeature home;
  struct Sent {
    WebClient to;
    uint8_t type;
    uint8_t request;
    std::string text;
  };
  std::vector<Sent> sent;
  uint32_t step{1000000};
  bool started{true};
  // The hooks' calls, when the test gives hooks.
  std::vector<std::string> hooked;

  explicit Device(bool hooks = false) {
    zilloscope_test::configure(controller);
    controller.setup();
    controller.set_time(zilloscope_test::noon());
    api.set_sender([this](WebClient to, WebClient, Bytes &&m) {
      sent.push_back({to, m.size() > 1 ? m[1] : uint8_t(0), m.size() > 2 ? m[2] : uint8_t(0),
                      std::string(m.begin() + (m.size() > 3 ? 3 : m.size()), m.end())});
    });
    HomeFeature::Hooks h;
    h.project = "test";
    if (hooks) {
      h.set_power = [this](bool on) { hooked.push_back(on ? "power on" : "power off"); };
      h.set_brightness = [this](float percent) { hooked.push_back("brightness " + std::to_string(int(percent))); };
      h.brightness = [] { return 42.0f; };
      h.mirror = true;
    }
    home.attach(api, [this] { return started ? &controller : nullptr; }, h);
    tick(3);
  }
  void tick(uint32_t steps = 1) {
    for (uint32_t i = 0; i < steps; i++)
      controller.tick(++step);
  }
  // Sent as a request numbered 7: the answers carry it back.
  void handle(WebClient client, uint8_t type, const Bytes &payload = {}) {
    sent.clear();
    Bytes message = WebApi::message(type, payload.data(), payload.size());
    message[2] = 7;
    api.handle(client, message.data(), message.size());
  }
  bool refused() const { return sent.size() == 1 && sent[0].type == uint8_t(zilloscope::MessageType::ERROR); }
};

bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

// A CALL payload: the service, then its arguments.
Bytes call(const std::string &service, const std::vector<std::pair<std::string, std::string>> &args = {}) {
  Bytes out = {uint8_t(service.size())};
  out.insert(out.end(), service.begin(), service.end());
  out.push_back(uint8_t(args.size()));
  for (const auto &arg : args) {
    out.push_back(uint8_t(arg.first.size()));
    out.insert(out.end(), arg.first.begin(), arg.first.end());
    out.push_back(uint8_t(arg.second.size()));
    out.push_back(uint8_t(arg.second.size() >> 8));
    out.insert(out.end(), arg.second.begin(), arg.second.end());
  }
  return out;
}

void test_request() {
  Device d;
  d.handle(5, HomeFeature::kRequest);
  check(d.sent.size() == 2 && d.sent[0].to == 5 && d.sent[1].to == 5, "request: INFO and STATE to the client");
  if (d.sent.size() != 2)
    return;
  const std::string &info = d.sent[0].text, &state = d.sent[1].text;
  check(d.sent[0].type == HomeFeature::kInfo && d.sent[1].type == HomeFeature::kState, "request: types");
  check(d.sent[0].request == 7 && d.sent[1].request == 7, "request: both answers carry its number");
  check(has(info, "\"project\":\"test\""), "info: project");
  check(has(info, "{\"name\":\"time\",\"type\":\"clock\"}") && has(info, "{\"name\":\"meteo\",\"type\":\"weather\"}"),
        "info: modes with their type");
  check(has(info, "\"effects\":[\"sparks\",\"fill\"]"), "info: effects in order");
  check(has(info, "\"notification_types\":[{\"name\":\"info\",\"value\":0},{\"name\":\"warning\",\"value\":1},"
                 "{\"name\":\"alert\",\"value\":2},{\"name\":\"text\",\"value\":4}]"),
        "info: notification types with their values");
  check(has(info, "\"mirror\":false"), "info: no mirror");
  check(has(state, "\"display\":\"" + d.controller.display_state() + "\""), "state: the display state");
  check(has(state, "\"mode\":\"time\"") && has(state, "\"on\":true") && has(state, "\"brightness\":100"),
        "state: mode, power, brightness");
  check(has(state, "\"inputs\":{") && has(state, "\"meteo."), "state: the inputs of the weather mode");
}

void test_call() {
  Device d;
  d.handle(1, HomeFeature::kCall, call("mode", {{"name", "meteo"}}));
  check(d.sent.size() == 1 && d.sent[0].type == HomeFeature::kState && has(d.sent[0].text, "\"mode\":\"meteo\""),
        "call: mode, then STATE to the sender");
  d.handle(1, HomeFeature::kCall, call("start_effect", {{"name", "fill"}}));
  d.tick();
  check(d.controller.mode() == "effects" && d.controller.effect() == "fill", "call: start_effect");
  d.handle(1, HomeFeature::kCall, call("notify", {{"type", "1"}, {"content", "Hello"}}));
  d.tick(2);
  check(d.controller.notification_text() == "Hello", "call: notify");
  d.handle(1, HomeFeature::kCall, call("mode", {{"name", "nowhere"}}));
  check(d.refused(), "call: an unknown mode is refused");
  d.handle(1, HomeFeature::kCall, call("nothing"));
  check(d.refused(), "call: an unknown service is refused");
  Bytes truncated = call("mode", {{"name", "time"}});
  truncated.pop_back();
  d.handle(1, HomeFeature::kCall, truncated);
  check(d.refused(), "call: a truncated payload is refused");
  Bytes more = call("mode", {{"name", "time"}});
  more[1 + 4] = 3;  // three arguments announced, one there
  d.handle(1, HomeFeature::kCall, more);
  check(d.refused() && d.controller.mode() != "time", "call: more arguments announced than sent, refused");
  Bytes extra = call("mode", {{"name", "time"}});
  extra.push_back(0);
  d.handle(1, HomeFeature::kCall, extra);
  check(d.refused(), "call: bytes past the last argument, refused");
}

void test_power_and_brightness() {
  Device d;
  d.handle(1, HomeFeature::kPower, {0});
  check(!d.controller.display_on() && d.sent.size() == 1 && has(d.sent[0].text, "\"on\":false"),
        "power: off through the controller");
  d.handle(1, HomeFeature::kBrightness, {30});
  check(int(d.controller.brightness_percent()) == 30, "brightness: through the controller");
  d.handle(1, HomeFeature::kBrightness, {101});
  check(d.refused(), "brightness: over 100 is refused");
  d.handle(1, HomeFeature::kPower, {2});
  check(d.refused(), "power: 2 is refused");

  Device h(true);
  h.handle(1, HomeFeature::kPower, {0});
  h.handle(1, HomeFeature::kBrightness, {55});
  check(h.hooked == std::vector<std::string>{"power off", "brightness 55"}, "hooks: the platform's power and brightness");
  check(h.controller.display_on(), "hooks: the controller left to the platform");
  check(has(h.sent[0].text, "\"brightness\":42"), "hooks: the brightness shown is the platform's");
  h.handle(1, HomeFeature::kRequest);
  check(has(h.sent[0].text, "\"mirror\":true"), "hooks: the mirror announced");
}

void test_update() {
  Device d;
  d.sent.clear();
  d.home.update();
  check(d.sent.empty(), "update: nothing built nor sent while no page is connected");
  d.handle(1, uint8_t(zilloscope::MessageType::HELLO_REQUEST));  // a page connects: its first message
  d.sent.clear();
  d.tick();
  d.home.update();
  check(d.sent.size() == 1 && d.sent[0].to == zilloscope::kBroadcast && d.sent[0].request == 0,
        "update: the first state to everyone, on the device's own (request 0)");
  d.sent.clear();
  d.home.update();
  d.tick();
  d.home.update();
  check(d.sent.empty(), "update: nothing while nothing changes");
  d.controller.call("mode", {{"name", "meteo"}});
  d.tick();
  d.home.update();
  check(d.sent.size() == 1 && has(d.sent[0].text, "\"mode\":\"meteo\""), "update: a change sent once");
  d.sent.clear();
  d.home.update();
  check(d.sent.empty(), "update: once per step");
  // A Home Assistant value the page's mirror needs: sent at the next step.
  d.controller.set_input("meteo.condition", "rainy");
  d.tick();
  d.home.update();
  check(d.sent.size() == 1 && has(d.sent[0].text, "\"meteo.condition\":\"rainy\""), "update: a new input sent");
  d.sent.clear();
  d.controller.set_input("meteo.condition", "rainy");  // the same value again
  d.tick();
  d.home.update();
  check(d.sent.empty(), "update: the same input again, nothing sent");
  d.controller.set_display_on(false);
  d.tick();
  d.home.update();
  check(d.sent.size() == 1 && has(d.sent[0].text, "\"on\":false"), "update: the display turned off, sent");
  // The page leaves: nothing more is built.
  d.api.closed(1);
  d.sent.clear();
  d.controller.call("mode", {{"name", "time"}});
  d.tick();
  d.home.update();
  check(d.sent.empty(), "update: the page has left, nothing sent");
  // An HTTP fallback client (negative) is not a connected page.
  d.handle(-2, uint8_t(zilloscope::MessageType::HELLO_REQUEST));
  d.sent.clear();
  d.tick();
  d.home.update();
  check(d.sent.empty(), "update: an HTTP fallback client gets no broadcast");
}

void test_no_controller() {
  Device d;
  d.started = false;
  d.handle(1, HomeFeature::kRequest);
  check(d.refused(), "no controller yet: refused");
  d.handle(1, HomeFeature::kState);
  d.started = true;
  d.handle(1, HomeFeature::kState);
  check(d.refused(), "STATE from a client: refused");
}

// CALL as tests/web-channel/vectors.txt has it, the bytes the page writes: notify, type 1, "Hello". REQUEST answered
// by INFO and STATE as payloads.txt has them (the page parses those); POWER and BRIGHTNESS answered by STATE.
void test_vectors(const zilloscope_test::WebVectors &v) {
  Device h;
  h.sent.clear();
  h.api.handle(1, v["home_request"].data(), v["home_request"].size());
  check(h.sent.size() == 2 && h.sent[0].type == HomeFeature::kInfo && h.sent[1].type == HomeFeature::kState &&
            h.sent[0].request == 7 && h.sent[1].request == 7,
        "vectors: home_request answered by INFO and STATE");
  if (h.sent.size() == 2) {
    check(v.same_payload("info", h.sent[0].text), "vectors: info");
    check(v.same_payload("state", h.sent[1].text), "vectors: state");
  }
  h.sent.clear();
  h.api.handle(1, v["power_off"].data(), v["power_off"].size());
  check(h.sent.size() == 1 && h.sent[0].type == HomeFeature::kState && h.sent[0].request == 8 &&
            has(h.sent[0].text, "\"on\":false"),
        "vectors: power_off answered by STATE");
  h.sent.clear();
  h.api.handle(1, v["brightness_40"].data(), v["brightness_40"].size());
  check(h.sent.size() == 1 && h.sent[0].type == HomeFeature::kState && h.sent[0].request == 9 &&
            has(h.sent[0].text, "\"brightness\":40"),
        "vectors: brightness_40 answered by STATE");

  Device d;
  d.sent.clear();
  d.api.handle(1, v["call_notify"].data(), v["call_notify"].size());
  check(!d.refused(), "vectors: call_notify taken");
  d.tick(2);
  check(d.controller.notification_text() == "Hello", "vectors: call_notify shows its text");
}

}  // namespace

int main(int argc, char **argv) {
  const zilloscope_test::WebVectors vectors(argc, argv);
  test_request();
  test_call();
  test_power_and_brightness();
  test_update();
  test_no_controller();
  test_vectors(vectors);
  if (g_failures != 0) {
    std::printf("home feature: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("home feature: OK\n");
  return 0;
}

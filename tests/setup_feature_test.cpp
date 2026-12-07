// Native tests of the web channel's setup feature (components/zilloscope_web/setup_feature.h): the procedures and the
// state on request, a session led through BEGIN, COMMAND, NEXT and CANCEL, RESET, STATE sent to every client while the
// live values change, refused messages; the messages the page writes and the payloads it reads, as
// tests/web-channel/vectors.txt and payloads.txt have them.
#include <cstdio>
#include <string>
#include <vector>

#include "../components/zilloscope/settings_store.h"
#include "../components/zilloscope_web/setup_feature.h"
#include "esphome/components/zilloscope_test_extension/test_extension.h"
#include "test_project.h"
#include "web_vectors.h"

using zilloscope::Controller;
using zilloscope::ControllerConfig;
using zilloscope::MemorySettingsStore;
using zilloscope::Registry;
using zilloscope::SetupFeature;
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

// A device: the test project's controller with the test extension (its assistant: press the button, then set the
// offset), its web channel with the setup feature, what it sent.
struct Device {
  ControllerConfig config{make_config()};
  Registry registry;
  Controller controller{(zilloscope_test::register_all(registry), zilloscope_test::test_extension_register(registry),
                         config),
                        registry};
  MemorySettingsStore store;
  WebApi api{35, 25};
  SetupFeature setup;
  struct Sent {
    WebClient to;
    uint8_t type;
    uint8_t request;
    std::string text;
  };
  std::vector<Sent> sent;
  uint32_t step{1000000};
  bool started{true};

  Device() {
    zilloscope_test::configure(controller);
    controller.add_extension("test");
    controller.set_settings_store(&store);
    controller.set_time(zilloscope_test::noon());
    controller.setup();
    api.set_sender([this](WebClient to, WebClient, Bytes &&m) {
      sent.push_back({to, m.size() > 1 ? m[1] : uint8_t(0), m.size() > 2 ? m[2] : uint8_t(0),
                      std::string(m.begin() + (m.size() > 3 ? 3 : m.size()), m.end())});
    });
    setup.attach(api, [this] { return started ? &controller : nullptr; });
    tick(3);
  }
  void tick(uint32_t steps = 1) {
    for (uint32_t i = 0; i < steps; i++) {
      controller.tick(++step);
      setup.update();
    }
  }
  // Sent as a request numbered 7: the answers carry it back.
  void handle(WebClient client, uint8_t type, const Bytes &payload = {}) {
    sent.clear();
    Bytes message = WebApi::message(type, payload.data(), payload.size());
    message[2] = 7;
    api.handle(client, message.data(), message.size());
  }
  void handle(WebClient client, const Bytes &message) {
    sent.clear();
    api.handle(client, message.data(), message.size());
  }
  bool refused() const { return sent.size() == 1 && sent[0].type == uint8_t(zilloscope::MessageType::ERROR); }
  bool answered(const std::string &part) const {
    return sent.size() == 1 && sent[0].type == SetupFeature::kState && sent[0].text.find(part) != std::string::npos;
  }
};

Bytes text(const std::string &s) {
  Bytes out = {uint8_t(s.size())};
  out.insert(out.end(), s.begin(), s.end());
  return out;
}

Bytes command(const std::string &key, const std::string &value) {
  Bytes out = text(key);
  out.push_back(uint8_t(value.size()));
  out.push_back(uint8_t(value.size() >> 8));
  out.insert(out.end(), value.begin(), value.end());
  return out;
}

void test_session() {
  Device d;
  d.handle(5, SetupFeature::kRequest);
  check(d.sent.size() == 2 && d.sent[0].type == SetupFeature::kProcedure && d.sent[1].type == SetupFeature::kState &&
            d.sent[0].request == 7 && d.sent[1].request == 7 && d.sent[0].to == 5,
        "request: a PROCEDURE per procedure, then STATE, to the client");
  d.handle(1, SetupFeature::kNext);
  check(d.refused(), "next without a session: refused");
  d.handle(1, SetupFeature::kBegin, text("unknown"));
  check(d.refused(), "begin of an unknown procedure: refused");
  d.handle(1, SetupFeature::kBegin, text("test"));
  check(d.answered("\"extension\":\"test\",\"step\":0"), "begin: STATE of the session to the sender");
  d.handle(1, SetupFeature::kNext);
  check(d.refused(), "next before the step's condition: refused");
  d.sent.clear();
  d.handle(1, SetupFeature::kCommand, command("mark", "press"));
  check(d.answered("\"ready\":true,\"live\":{}"),
        "command: answered, the step's condition met (its live values come at the next step): " +
            (d.sent.empty() ? std::string("nothing") : d.sent[0].text));
  d.sent.clear();
  d.tick();
  check(d.sent.size() == 1 && d.sent[0].to == zilloscope::kBroadcast && d.sent[0].type == SetupFeature::kState &&
            d.sent[0].text.find("\"ready\":true,\"live\":{\"presses\":\"1\"}") != std::string::npos,
        "update: the new live values to every client");
  d.sent.clear();
  d.tick();
  check(d.sent.empty(), "update: nothing while nothing changes");
  d.handle(1, SetupFeature::kNext);
  check(d.answered("\"step\":1"), "next: the second step");
  d.handle(1, SetupFeature::kCommand, command("offset", "4"));
  d.handle(1, SetupFeature::kNext);
  check(d.answered("\"extension\":\"\"") && d.answered("\"test\":\"set 2026-11-27\"") &&
            d.answered("\"defaults\":{\"test\":{\"offset\":\"4\"}}"),
        "next after the last step: applied, its state and the result in use");
  d.handle(1, SetupFeature::kReset, text("test"));
  check(d.answered("\"test\":\"not set\"") && d.answered("\"defaults\":{\"test\":{}}"), "reset: forgotten");
  d.handle(1, SetupFeature::kBegin, text("test"));
  d.handle(1, SetupFeature::kCancel);
  check(d.answered("\"extension\":\"\""), "cancel: the session ended");
  d.handle(1, SetupFeature::kProcedure);
  check(d.refused(), "PROCEDURE from a client: refused");
  d.handle(1, SetupFeature::kCancel, Bytes{1});
  check(d.refused(), "cancel with a payload: refused");
  d.started = false;
  d.handle(1, SetupFeature::kRequest);
  check(d.refused(), "no controller yet: refused");
}

// Live values that change at every step (an IMU's readings): sent at most every kLiveEvery steps, the last ones
// still sent once they settle; a change of the step's condition at once (on the device, 30 messages a second to each
// client exhausted its memory: PLAN-CAPABILITIES H24).
void test_live_rate() {
  Device d;
  d.handle(1, SetupFeature::kBegin, text("test"));
  d.tick();
  d.sent.clear();
  size_t states = 0;
  for (int i = 0; i < 24; i++) {
    const Bytes payload = command("mark", "press");
    const Bytes message = WebApi::message(SetupFeature::kCommand, payload.data(), payload.size());
    d.api.handle(1, message.data(), message.size());
    d.tick();
  }
  for (const auto &m : d.sent)
    states += m.type == SetupFeature::kState && m.to == zilloscope::kBroadcast;
  check(states >= 3 && states <= 5, "live rate: 24 changing steps, " + std::to_string(states) + " broadcasts");
  check(d.sent.size() > 1 && d.sent[1].text.find("\"ready\":true") != std::string::npos,
        "live rate: the condition met sent at once");
  d.sent.clear();
  d.tick(SetupFeature::kLiveEvery);
  check(!d.sent.empty() && d.sent.back().text.find("\"presses\":\"24\"") != std::string::npos,
        "live rate: the last values sent once settled");
}

void test_procedure_json() {
  zilloscope::SetupInfo info;
  info.title = "T";
  info.version = 2;
  info.results = {"a"};
  zilloscope::SetupStepInfo step;
  step.instruction = "GO \"NOW\"";
  step.values.push_back({"v", "Value", "g"});
  zilloscope::SetupControl slider;
  slider.kind = zilloscope::SetupControl::Kind::SLIDER;
  slider.key = "s";
  slider.label = "Slide";
  slider.min = -1.5f;
  slider.max = 2;
  slider.step = 0.5f;
  step.controls.push_back(slider);
  info.steps.push_back(step);
  check(SetupFeature::procedure("x", info) ==
            "{\"extension\":\"x\",\"title\":\"T\",\"version\":2,\"results\":[\"a\"],\"steps\":[{\"instruction\":"
            "\"GO \\\"NOW\\\"\",\"values\":[{\"key\":\"v\",\"label\":\"Value\",\"unit\":\"g\"}],\"controls\":[{\"kind\":"
            "\"slider\",\"key\":\"s\",\"label\":\"Slide\",\"min\":-1.5,\"max\":2,\"step\":0.5}]}]}",
        "procedure: its JSON (" + SetupFeature::procedure("x", info) + ")");
}

// The messages the page writes, as vectors.txt has them; PROCEDURE and STATE as payloads.txt has them (the page
// parses those).
void test_vectors(const zilloscope_test::WebVectors &v) {
  Device d;
  d.handle(1, v["setup_request"]);
  check(d.sent.size() == 2, "vectors: setup_request answered by PROCEDURE and STATE");
  if (d.sent.size() == 2) {
    check(v.same_payload("setup_procedure", d.sent[0].text), "vectors: setup_procedure");
    check(v.same_payload("setup_state", d.sent[1].text), "vectors: setup_state");
  }
  d.handle(1, v["setup_begin"]);
  check(d.answered("\"extension\":\"test\""), "vectors: setup_begin");
  d.handle(1, v["setup_command"]);
  d.tick();
  check(d.controller.setup_ready(), "vectors: setup_command pressed the button");
  d.handle(1, v["setup_next"]);
  check(d.answered("\"step\":1"), "vectors: setup_next");
  d.handle(1, v["setup_cancel"]);
  check(d.answered("\"extension\":\"\""), "vectors: setup_cancel");
  d.handle(1, v["setup_reset"]);
  check(d.answered("\"test\":\"not set\""), "vectors: setup_reset");
}

}  // namespace

int main(int argc, char **argv) {
  const zilloscope_test::WebVectors vectors(argc, argv);
  test_session();
  test_live_rate();
  test_procedure_json();
  test_vectors(vectors);
  std::printf("setup feature: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}

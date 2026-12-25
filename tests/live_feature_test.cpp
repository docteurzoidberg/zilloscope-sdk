// Native tests of the web channel's live feature (components/zilloscope_web/live_feature.h): subscribing, the
// snapshots (at once for a new subscriber, when a live effect starts, restarts or comes back, every 10 s, in parts
// when large), the values in groups of 4 steps, nothing without a subscriber nor a live effect, refused messages; a
// mirror fed only with the messages draws the device's frames. The messages it reads and writes are checked against
// tests/web-channel/vectors.txt.
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../components/zilloscope/live_state.h"
#include "../components/zilloscope_web/live_feature.h"
#include "../projects/megazillo/esphome/components/megazillo_effects/megazillo_effect_marbles/marbles.h"
#include "test_project.h"
#include "web_vectors.h"

using zilloscope::Capability;
using zilloscope::capability_bit;
using zilloscope::Controller;
using zilloscope::ControllerConfig;
using zilloscope::LiveFeature;
using zilloscope::Registry;
using zilloscope::Sensed;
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

std::string hex(const Bytes &bytes) {
  std::string out;
  char two[3];
  for (uint8_t b : bytes) {
    std::snprintf(two, sizeof two, "%02x", b);
    out += two;
  }
  return out;
}

constexpr uint32_t kFirst = 1000000;

ControllerConfig make_config() {
  ControllerConfig c;
  c.project = "test";
  c.fingerprint = "0123abcd";
  c.width = 35;
  c.height = 25;
  c.default_mode = "time";
  c.splash = false;
  c.waiting_min_ms = 0;
  c.capabilities = capability_bit(Capability::MOTION);
  return c;
}

struct Display {
  ControllerConfig config{make_config()};
  Registry registry;
  std::unique_ptr<Controller> controller;

  explicit Display(bool mirror) {
    zilloscope_test::register_all(registry);
    megazillo::register_marbles(registry);
    controller.reset(new Controller(config, registry));
    zilloscope_test::configure(*controller);
    controller->add_effect("roll", "roll", {});
    controller->add_effect("marbles", "marbles", {{"count", "80"}});
    controller->setup();
    controller->set_time(zilloscope_test::noon());
    if (mirror)
      controller->set_mirror_mode();
  }
};

// A device: its controller, its channel with the live feature, what it sent; its values shaken at each step.
struct Device : Display {
  WebApi api{35, 25};
  LiveFeature live;
  struct Sent {
    WebClient to;
    Bytes message;
    uint8_t type() const { return message.size() > 1 ? message[1] : 0; }
    uint8_t request() const { return message.size() > 2 ? message[2] : 0; }
  };
  std::vector<Sent> sent;
  uint32_t step{kFirst};
  zilloscope::Rng shaking{11};
  Sensed sensed;
  bool shake{true};
  std::map<uint32_t, uint32_t> frames;

  Device() : Display(false) {
    api.set_sender([this](WebClient to, WebClient, Bytes &&m) { sent.push_back({to, m}); });
    live.attach(api, [this] { return controller.get(); });
    sensed.acceleration[1] = 1;
    tick(3);
  }
  void tick(uint32_t steps = 1) {
    for (uint32_t i = 0; i < steps; i++) {
      if (shake) {
        sensed.acceleration[0] = float(int(shaking.below(513)) - 256) / 256;
        if (shaking.below(40) == 0)
          sensed.taps++;
      }
      controller->set_sensed(sensed);
      controller->tick(++step);
      frames[step] = zilloscope_test::frame_hash(controller->frame());
      live.update();
    }
  }
  void handle(WebClient client, const Bytes &message) { api.handle(client, message.data(), message.size()); }
  void subscribe(WebClient client, uint8_t on, uint8_t request = 7) {
    Bytes message = WebApi::message(LiveFeature::kSubscribe, &on, 1);
    message[2] = request;
    handle(client, message);
  }
  void live_effect(const std::string &name) {
    controller->call("mode", {{"name", "effects"}});
    controller->call("start_effect", {{"name", name}});
    controller->set_capability_present(Capability::MOTION, true);
  }
  size_t count(uint8_t type, WebClient to) const {
    size_t n = 0;
    for (const Sent &s : sent)
      n += s.type() == type && s.to == to;
    return n;
  }
};

// A client of the channel (the relay) that hands what it gets to a mirror, through LiveReader.
struct Follower {
  Display mirror{true};
  zilloscope::LiveReader reader;
  int bad{0};

  void read(const Bytes &message) {
    if (message.size() > zilloscope::kWebMaxMessage ||
        !reader.read(*mirror.controller, message.data(), message.size()))
      bad++;
  }
};

void test_subscribe(const zilloscope_test::WebVectors &vectors) {
  Device d;
  d.handle(5, vectors["live_subscribe"]);
  check(d.live.subscribers() == 1 && d.sent.empty(), "subscribe: taken, nothing sent without a live effect");
  d.tick(40);
  check(d.sent.empty(), "subscribe: no live effect, nothing sent");
  d.subscribe(zilloscope::kWebHttpClient, 1);
  check(d.sent.size() == 1 && d.sent[0].type() == uint8_t(zilloscope::MessageType::ERROR) && d.live.subscribers() == 1,
        "subscribe: refused from the HTTP fallback");
  d.sent.clear();
  d.subscribe(6, 2);
  check(d.sent.size() == 1 && d.sent[0].type() == uint8_t(zilloscope::MessageType::ERROR), "subscribe: 2 refused");
  d.sent.clear();
  Bytes snapshot = WebApi::message(LiveFeature::kSnapshot, Bytes{0, 0, 0, 1, 0}.data(), 5);
  d.handle(6, snapshot);
  check(d.sent.size() == 1 && d.sent[0].type() == uint8_t(zilloscope::MessageType::ERROR),
        "subscribe: a SNAPSHOT from a client refused");
  d.sent.clear();

  // A live effect starts: a snapshot to the subscriber, then the values by 4 steps
  d.live_effect("roll");
  d.tick();
  check(d.count(LiveFeature::kSnapshot, 5) == 1 && d.sent[0].request() == 0 && d.count(LiveFeature::kSnapshot, 6) == 0,
        "live effect: a snapshot to the subscriber only");
  // (the values recorded up to the snapshot went just before it: a mirror behind still draws those steps)
  const size_t before = d.count(LiveFeature::kSensed, 5);
  d.tick(3);
  check(d.count(LiveFeature::kSensed, 5) == before, "values: not before 4 steps");
  d.tick();
  check(d.count(LiveFeature::kSensed, 5) == before + 1, "values: the 4 steps after the snapshot in one message");

  // The values' bytes, against the vectors
  d.shake = false;
  d.sensed.acceleration[0] = 0.5f;
  d.sensed.acceleration[1] = -0.25f;
  d.sensed.acceleration[2] = 1;
  d.sensed.taps = 3;
  d.tick(4);  // the values the controller reads at a step are those set before the previous one (quantize, at once)
  d.sent.clear();
  d.controller->call("start_effect", {{"name", "roll"}});  // restarted: the values so far, then a snapshot
  d.tick();
  d.sent.clear();
  d.tick(3);
  d.tick();
  bool found = false;
  for (const auto &s : d.sent)
    if (s.type() == LiveFeature::kSensed) {
      found = true;
      check(s.message == vectors["live_sensed"], "values: the bytes of vectors.txt's live_sensed (" + hex(s.message) + ")");
    }
  check(found, "values: sent after a restart");

  // Unsubscribed: nothing more
  d.sent.clear();
  d.subscribe(5, 0);
  d.tick(400);
  check(d.live.subscribers() == 0 && d.sent.empty(), "unsubscribe: nothing more");
}

// A snapshot at once for a new subscriber, every 10 s, at a restart, when the effect comes back; none for a client
// that left.
void test_cadence() {
  Device d;
  d.live_effect("roll");
  d.tick(10);
  d.subscribe(5, 1, 9);
  check(d.count(LiveFeature::kSnapshot, 5) == 1 && d.sent.back().request() == 9,
        "a new subscriber: a snapshot at once, carrying its request's number");
  d.tick(1);
  check(d.count(LiveFeature::kSnapshot, 5) == 1, "a new subscriber: one snapshot, not another at the next step");
  d.sent.clear();
  d.tick(LiveFeature::kSnapshotEvery);
  check(d.count(LiveFeature::kSnapshot, 5) == 1, "every 10 s: a snapshot");
  check(d.count(LiveFeature::kSensed, 5) == LiveFeature::kSnapshotEvery / LiveFeature::kStepsPerMessage,
        "every step's values, by 4 (" + std::to_string(d.count(LiveFeature::kSensed, 5)) + " messages)");
  d.subscribe(6, 1);
  d.sent.clear();
  d.controller->call("start_effect", {{"name", "roll"}});
  d.tick();
  check(d.count(LiveFeature::kSnapshot, 5) == 1 && d.count(LiveFeature::kSnapshot, 6) == 1,
        "a restart: a snapshot to every subscriber");
  d.sent.clear();
  d.controller->call("mode", {{"name", "time"}});
  d.tick(20);
  check(d.count(LiveFeature::kSnapshot, 5) == 0 && d.count(LiveFeature::kSensed, 5) <= 1,
        "another mode: nothing but the last values");
  d.sent.clear();
  d.controller->call("mode", {{"name", "effects"}});
  d.tick(2);
  check(d.count(LiveFeature::kSnapshot, 5) == 1, "back to the live effect: a snapshot");
  d.controller->set_capability_present(Capability::MOTION, false);
  d.tick(5);
  d.sent.clear();
  d.controller->set_capability_present(Capability::MOTION, true);
  d.tick(2);
  check(d.count(LiveFeature::kSnapshot, 5) == 1, "the motion capability back: a snapshot");
  d.api.closed(6);
  d.sent.clear();
  d.tick(LiveFeature::kSnapshotEvery);
  check(d.live.subscribers() == 1 && d.count(LiveFeature::kSnapshot, 6) == 0 && d.count(LiveFeature::kSensed, 6) == 0,
        "a client that left: nothing more to it");
}

// A mirror fed only through the messages, joining late, follows the device: a small snapshot (roll) and one in
// parts (80 marbles: 1.3 KB).
void test_follow(const std::string &effect, size_t parts) {
  Device d;
  d.live_effect(effect);
  d.tick(200);
  Follower f;
  d.subscribe(5, 1);
  size_t largest = 0, snapshot_parts = 0;
  int compared = 0, different = 0, unknown = 0;
  for (int i = 0; i < 1500; i++) {
    for (const auto &s : d.sent) {
      if (s.to != 5)
        continue;
      largest = std::max(largest, s.message.size());
      if (s.type() == LiveFeature::kSnapshot && snapshot_parts == 0)
        snapshot_parts = s.message[zilloscope::kWebHeader + 3];
      f.read(s.message);
    }
    d.sent.clear();
    Controller &m = *f.mirror.controller;
    m.set_time(zilloscope_test::noon());
    m.mirror(d.controller->display_state(), d.controller->notification_text());
    m.tick(d.step - 15);  // a mirror draws the past
    if (i >= 20) {
      compared++;
      if (!m.frame_known())
        unknown++;
      else if (zilloscope_test::frame_hash(m.frame()) != d.frames[m.step()])
        different++;
    }
    d.tick();
  }
  check(f.bad == 0 && snapshot_parts == parts && largest <= zilloscope::kWebMaxMessage,
        effect + ": snapshots in " + std::to_string(snapshot_parts) + " part(s), messages of " +
            std::to_string(largest) + " bytes at most");
  check(compared > 1000 && different == 0 && unknown == 0 && f.reader.snapshots() >= 5,
        effect + ": a mirror fed by the messages draws the device's frames (" + std::to_string(different) +
            " different, " + std::to_string(unknown) + " unknown, " + std::to_string(f.reader.snapshots()) +
            " snapshots)");
}

// The reader: parts out of order, a part missed, a truncated or foreign message.
void test_reader() {
  Device d;
  d.live_effect("marbles");
  d.tick(5);
  d.subscribe(5, 1);
  std::vector<Bytes> parts;
  for (const auto &s : d.sent)
    if (s.type() == LiveFeature::kSnapshot)
      parts.push_back(s.message);
  check(parts.size() == 2, "reader: 80 marbles in two parts");
  if (parts.size() != 2)
    return;
  Display mirror(true);
  zilloscope::LiveReader reader;
  Controller &m = *mirror.controller;
  check(!reader.read(m, parts[1].data(), parts[1].size()) && reader.snapshots() == 0,
        "reader: a second part without the first, dropped");
  check(reader.read(m, parts[0].data(), parts[0].size()) && reader.snapshots() == 0, "reader: a first part, kept");
  Bytes other = parts[1];
  other[zilloscope::kWebHeader] ^= 1;  // another snapshot's number
  check(!reader.read(m, other.data(), other.size()) && reader.snapshots() == 0,
        "reader: a part of another snapshot, both dropped");
  check(!reader.read(m, parts[1].data(), parts[1].size()) && reader.snapshots() == 0,
        "reader: the rest of a dropped snapshot, dropped");
  check(reader.read(m, parts[0].data(), parts[0].size()) && reader.read(m, parts[1].data(), parts[1].size()) &&
            reader.snapshots() == 1,
        "reader: both parts in order, a snapshot");
  Bytes truncated = parts[0];
  truncated.resize(zilloscope::kWebHeader + 2);
  check(!reader.read(m, truncated.data(), truncated.size()), "reader: a truncated part refused");
  d.sent.clear();
  d.tick(4);
  Bytes sensed;
  for (const auto &s : d.sent)
    if (s.type() == LiveFeature::kSensed)
      sensed = s.message;
  check(!sensed.empty() && reader.read(m, sensed.data(), sensed.size()), "reader: values read");
  sensed.push_back(0);
  check(!reader.read(m, sensed.data(), sensed.size()), "reader: values with a byte more refused");
  sensed.resize(sensed.size() - 3);
  check(!reader.read(m, sensed.data(), sensed.size()), "reader: truncated values refused");
  const Bytes hello = WebApi::message(zilloscope::MessageType::PING, Bytes{1, 2, 3, 4}.data(), 4);
  check(!reader.read(m, hello.data(), hello.size()), "reader: another type refused");
}

}  // namespace

int main(int argc, char **argv) {
  const zilloscope_test::WebVectors vectors(argc, argv);
  test_subscribe(vectors);
  test_cadence();
  test_follow("roll", 1);
  test_follow("marbles", 2);
  test_reader();
  std::printf("live feature: %d failure(s)\n", g_failures);
  return g_failures ? 1 : 0;
}

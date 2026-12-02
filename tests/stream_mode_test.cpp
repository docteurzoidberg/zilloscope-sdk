// Native tests of the controller's stream mode (controller.h): entered and left by the E1.31 sources, held by
// start_stream, left by stop_stream or another mode, the current stream then ignored until it ends.
#include <cstdio>
#include <string>

#include "e131_packets.h"
#include "test_project.h"

using zilloscope::Controller;
using zilloscope::ControllerConfig;
using zilloscope::Registry;
using zilloscope_test::build_packet;
using zilloscope_test::PacketSpec;

namespace {

// The "live" field of a published display state (controller.h: "2;project;…;seed;live;clock").
char live_field(const std::string &state) {
  size_t at = 0;
  for (int i = 0; i < 16; i++)
    at = state.find(';', at) + 1;
  return state[at];
}

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

constexpr uint32_t kStart = 1000000;  // first step
// Display size of the current pass (main runs every test at 35 x 25 and at 192 x 64).
uint16_t g_width = 192, g_height = 64;
constexpr uint32_t kTimeoutSteps = zilloscope::kE131DataLossTimeoutMs / zilloscope::kStepMs + 2;

struct Bench {
  ControllerConfig config;
  Registry registry;
  Controller controller;
  uint32_t step{kStart};
  uint8_t sequence{0};

  static ControllerConfig make_config() {
    ControllerConfig c;
    c.width = g_width;
    c.height = g_height;
    c.default_mode = "time";
    c.splash = false;
    c.waiting_min_ms = 0;
    return c;
  }
  Bench() : config(make_config()), controller((zilloscope_test::register_all(registry), config), registry) {
    zilloscope_test::configure(controller);
    controller.setup();
    zilloscope::WallClock clock;
    clock.valid = true;
    clock.year = 2026;
    clock.month = 11;
    clock.day = 26;
    clock.hour = 12;
    controller.set_time(clock);
  }
  void tick(uint32_t steps = 1) {
    for (uint32_t i = 0; i < steps; i++)
      controller.tick(++step);
  }
  // A whole frame (every universe) of one colour from a source, or its termination.
  void frame(uint8_t value, uint8_t cid_last = 1, uint8_t priority = 100, bool terminated = false) {
    sequence++;
    for (int u = 0; u < controller.e131_universe_count(); u++) {
      PacketSpec s;
      s.universe = uint16_t(controller.e131_first_universe() + u);
      s.values.assign(510, value);
      s.cid[15] = cid_last;
      s.priority = priority;
      s.sequence = sequence;
      if (terminated)
        s.options = zilloscope::kE131OptionStreamTerminated;
      const auto p = build_packet(s);
      controller.e131(p.data(), p.size());
    }
  }
  // Frames every step for `steps` steps.
  void stream(uint32_t steps, uint8_t value, uint8_t cid_last = 1, uint8_t priority = 100) {
    for (uint32_t i = 0; i < steps; i++) {
      frame(value, cid_last, priority);
      tick();
    }
  }
  const std::string &mode() const { return controller.mode(); }
  uint8_t pixel(int i) const { return controller.canvas().data()[i]; }
};

void test_auto_enter_and_timeout() {
  Bench b;
  b.tick(3);
  check(b.mode() == "time", "auto: clock after the start");
  b.stream(3, 200);
  check(b.mode() == "stream" && b.controller.stream_live(), "auto: the first frames enter the stream mode");
  check(b.pixel(0) == 200 && b.pixel(int(b.config.width) * b.config.height * 3 - 1) == 200, "auto: the frame is shown");
  check(live_field(b.controller.display_state()) == '1', "auto: published as live");
  b.tick(kTimeoutSteps - 4);
  check(b.mode() == "stream", "auto: still there just before the timeout");
  b.tick(4);
  check(b.mode() == "time", "auto: back to the previous mode after 2.5 s of silence");
}

void test_termination() {
  Bench b;
  b.tick(3);
  b.controller.call("mode", {{"name", "meteo"}});
  b.tick();
  b.stream(3, 50);
  check(b.mode() == "stream", "terminated: in the stream mode");
  b.frame(0, 1, 100, true);
  b.tick();
  check(b.mode() == "meteo", "terminated: back to the previous mode at once");
}

void test_held() {
  Bench b;
  b.tick(3);
  check(b.controller.call("start_stream", {}), "held: start_stream");
  b.tick();
  check(b.mode() == "stream" && !b.controller.stream_live(), "held: waiting screen without a source");
  check(live_field(b.controller.display_state()) == '0', "held: published as waiting");
  b.stream(3, 120);
  check(b.mode() == "stream" && b.pixel(0) == 120, "held: the source is shown");
  b.tick(kTimeoutSteps + 5);
  check(b.mode() == "stream" && !b.controller.stream_live(), "held: stays after the stream, waiting again");
  check(b.controller.call("stop_stream", {}), "held: stop_stream");
  b.tick();
  check(b.mode() == "time", "held: stop_stream goes back to the previous mode");
}

void test_stop_mutes() {
  Bench b;
  b.tick(3);
  b.stream(3, 90);
  check(b.mode() == "stream", "mute: in the stream mode");
  b.controller.call("stop_stream", {});
  b.tick();
  check(b.mode() == "time" && b.controller.stream_muted(), "mute: stop_stream leaves, the stream is ignored");
  b.stream(20, 90);
  check(b.mode() == "time", "mute: the ignored stream does not come back");
  b.tick(kTimeoutSteps + 1);
  check(!b.controller.stream_muted(), "mute: lifted once the stream has ended");
  b.stream(2, 90);
  check(b.mode() == "stream", "mute: a new stream enters again");
}

void test_other_mode_mutes() {
  Bench b;
  b.tick(3);
  b.stream(3, 90);
  b.controller.call("mode", {{"name", "effects"}});
  b.stream(10, 90);
  check(b.mode() == "effects", "other mode: asked during a stream, it stays");
  b.frame(0, 1, 100, true);
  b.tick();
  check(!b.controller.stream_muted(), "other mode: the mute ends with the stream's termination");
  b.stream(2, 90);
  check(b.mode() == "stream", "other mode: the next stream enters");
}

void test_waiting() {
  Bench b;
  b.controller.set_time(zilloscope::WallClock{});  // no clock yet: the start waits
  b.stream(3, 70);
  check(b.mode().empty() || b.mode() != "time", "waiting: no mode before the end of the wait");
  zilloscope::WallClock clock;
  clock.valid = true;
  clock.year = 2026;
  b.controller.set_time(clock);
  b.stream(3, 70);
  check(b.mode() == "stream" && b.pixel(0) == 70, "waiting: a stream asked during the wait is shown when it ends");
  b.tick(kTimeoutSteps + 1);
  check(b.mode() == "time", "waiting: then the default mode");
}

void test_arbitration() {
  Bench b;
  b.tick(3);
  b.stream(2, 10, 2, 100);
  b.frame(250, 3, 150);
  b.frame(10, 2, 100);
  b.tick();
  check(b.pixel(0) == 250, "arbitration: the higher priority is shown");
  b.frame(0, 3, 150, true);
  b.frame(11, 2, 100);
  b.tick();
  check(b.mode() == "stream" && b.pixel(0) == 11, "arbitration: back to the lower source at its termination");
}

// A new stream starts from black: the universes it does not send show nothing of the stream before it.
void test_new_stream_starts_black() {
  Bench b;
  b.tick(3);
  b.stream(3, 200);
  b.frame(0, 1, 100, true);  // terminated
  b.tick();
  check(b.mode() == "time", "new stream: the first one has ended");
  PacketSpec s;
  s.universe = b.controller.e131_first_universe();
  s.values.assign(510, 50);
  s.cid[15] = 2;
  const auto p = build_packet(s);
  b.controller.e131(p.data(), p.size());
  b.tick();
  const int last = int(b.config.width) * b.config.height * 3 - 1;
  check(b.mode() == "stream" && b.pixel(0) == 50, "new stream: its universe is shown");
  check(b.controller.e131_universe_count() == 1 || b.pixel(last) == 0,
        "new stream: black where it sends nothing, not the last stream's pixels");
}

}  // namespace

int main() {
  const uint16_t sizes[][2] = {{35, 25}, {192, 64}};
  for (const auto &size : sizes) {
    g_width = size[0];
    g_height = size[1];
    const int before = g_failures;
    test_auto_enter_and_timeout();
    test_termination();
    test_held();
    test_stop_mutes();
    test_other_mode_mutes();
    test_waiting();
    test_arbitration();
    test_new_stream_starts_black();
    std::printf("stream mode, %d x %d: %d failure(s)\n", g_width, g_height, g_failures - before);
  }
  return g_failures == 0 ? 0 : 1;
}

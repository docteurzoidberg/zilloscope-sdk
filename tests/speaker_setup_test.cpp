// Native tests of the speaker capability's setup assistant (components/zilloscope_speaker/speaker_setup.h): a trial
// button for each notification type that sounds, a trial's SOUND event (quiet hours or not), the chimes' volume
// (the slider's during a session, the kept one after, none without one), and the volume read back.
#include <cmath>
#include <cstdio>
#include <string>

#include "../components/zilloscope_speaker/speaker_extension.h"
#include "../components/zilloscope_speaker/speaker_setup.h"

using namespace zilloscope;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

void test_procedure() {
  SpeakerProcedure procedure(0b0110);  // warning, alert
  const auto &controls = procedure.info().steps.at(0).controls;
  check(controls.size() == 3 && controls[0].key == "volume" && controls[1].key == "try.warning" &&
            controls[2].key == "try.alert",
        "controls: the slider, a trial for each type that sounds");
  procedure.use({});
  check(std::isnan(procedure.volume()), "volume: none kept, the player's");
  procedure.begin(StepContext());
  SetupValues live;
  procedure.on_step(0, StepContext(), live);
  check(procedure.volume() == 50 && live.at("volume") == "50", "session: the slider starts at 50 %");
  procedure.on_command(0, "volume", "35");
  procedure.on_command(0, "try.alert", "press");
  check(procedure.take_trial() == "alert" && procedure.take_trial().empty(), "trial: taken once");
  procedure.on_step(0, StepContext(), live);
  check(procedure.volume() == 35 && live.at("last") == "alert at 35 %", "trial: at the slider's volume");
  const SetupValues result = procedure.result();
  check(result.at("volume") == "35", "result: the volume");
  procedure.use(result);
  check(procedure.volume() == 35, "volume: the one kept");
  procedure.begin(StepContext());
  check(procedure.volume() == 35, "session: starts at the one kept");
  procedure.on_command(0, "volume", "80");
  procedure.use(result);  // cancelled: the one kept again
  check(procedure.volume() == 35, "cancel: the one kept again");
  procedure.use({{"volume", "120"}});
  check(std::isnan(procedure.volume()), "volume: out of range, none");
}

void test_extension() {
  Params params;
  params["notifications"] = "4";  // alert
  params["quiet_from_min"] = "0";
  params["quiet_to_min"] = "1439";  // quiet all day: the trials sound all the same
  SpeakerExtension extension(params);
  extension.setup()->use({{"volume", "20"}});
  check(extension.chime_volume() == 20, "extension: the chimes' volume");
  StepContext context;
  context.present = capability_bit(Capability::SPEAKER);
  context.clock.valid = true;
  context.clock.hour = 12;
  check(!extension.sounds(2, context), "extension: quiet hours, no notification sound");
  extension.setup()->begin(context);
  extension.setup()->on_command(0, "try.alert", "press");
  StepRequests requests;
  extension.on_step(context, requests);
  check(requests.events.size() == 1 && requests.events[0].first == EventKind::SOUND &&
            requests.events[0].second == "alert",
        "extension: a trial sounds whatever the quiet hours");
  requests = StepRequests();
  extension.on_step(context, requests);
  check(requests.events.empty(), "extension: once");
}

}  // namespace

int main() {
  test_procedure();
  test_extension();
  std::printf("speaker setup: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}

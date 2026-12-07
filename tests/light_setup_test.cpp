// Native tests of the light capability's setup assistant (components/zilloscope_light/light_setup.h): a point added,
// replaced, the points it contradicts gone (the curve stays increasing), a full curve, the points as text, the
// procedure led (the slider shown at once, two points at least), and the extension that follows the learned curve,
// then the YAML's again.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../components/zilloscope_light/light_extension.h"
#include "../components/zilloscope_light/light_setup.h"

using namespace zilloscope;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

void test_points() {
  std::vector<CurvePoint> points;
  keep_curve_point(points, {300, 60});
  keep_curve_point(points, {5, 10});
  check(curve_points_text(points) == "5:10,300:60", "points: added by increasing lux (" + curve_points_text(points) + ")");
  keep_curve_point(points, {400, 70});
  check(curve_points_text(points) == "5:10,400:70", "points: one at a close illuminance replaced");
  keep_curve_point(points, {50, 80});
  check(curve_points_text(points) == "5:10,50:80", "points: the lighter one darker than the new one gone (" +
                                                       curve_points_text(points) + ")");
  keep_curve_point(points, {1, 30});
  check(curve_points_text(points) == "1:30,50:80", "points: the darker one brighter than the new one gone (" +
                                                       curve_points_text(points) + ")");
  points.clear();
  for (int i = 0; i < 8; i++)
    keep_curve_point(points, {std::pow(10.0f, float(i) * 0.5f), float(10 + i * 10)});
  check(points.size() == 8, "points: eight");
  keep_curve_point(points, {std::pow(10.0f, 3.75f) , 85});
  check(points.size() == 8 && curve_points_text(points).find("5623.4:85") != std::string::npos,
        "points: full, the nearest gives way (" + curve_points_text(points) + ")");
  std::vector<CurvePoint> back;
  check(parse_curve_points("3:8,120:35,800:80", back) && back.size() == 3 && back[1].lux == 120 &&
            back[1].percent == 35,
        "text: read back");
  check(!parse_curve_points("", back) && !parse_curve_points("3:8,2:9", back) && !parse_curve_points("3:8;1", back) &&
            !parse_curve_points("3:108", back),
        "text: malformed refused");
}

struct Lead {
  explicit Lead(LightProcedure &p) : procedure(p) {}
  LightProcedure &procedure;
  uint32_t step{100};
  SetupValues live;
  void run(float lux, uint32_t steps = 1) {
    for (uint32_t i = 0; i < steps; i++) {
      StepContext context;
      context.step = ++step;
      context.present = capability_bit(Capability::LIGHT);
      context.raw.lux = context.sensed.lux = lux;
      live.clear();
      procedure.on_step(0, context, live);
    }
  }
};

void test_procedure() {
  AutoBrightness yaml;
  check(parse_auto_brightness("10:20,1000:90;2000;3;5", yaml), "yaml curve");
  LightProcedure procedure(yaml);
  procedure.use({});
  Lead lead(procedure);
  StepContext context;
  context.raw.lux = 10;
  procedure.begin(context);
  lead.run(10);
  check(lead.live.at("brightness") == "20" && lead.live.at("points") == "10:20,1000:90",
        "procedure: begins from the curve in use (" + lead.live.at("brightness") + ")");
  check(procedure.preview(lead.step) == 20 && procedure.preview(lead.step + 1) < 0,
        "procedure: shown at this step only");
  check(!procedure.ready(0), "procedure: nothing kept yet");
  procedure.on_command(0, "brightness", "8");
  lead.run(12);
  check(lead.live.at("brightness") == "8" && procedure.preview(lead.step) == 8, "procedure: the slider shown at once");
  procedure.on_command(0, "keep", "press");
  lead.run(12);
  check(procedure.ready(0) && lead.live.at("points") == "12:8,1000:90", "procedure: kept, the YAML's dark point "
                                                                         "replaced (" + lead.live.at("points") + ")");
  const SetupValues result = procedure.result();
  procedure.use(result);
  const AutoBrightness &curve = procedure.curve();
  check(curve.count == 2 && curve.lux[0] == 12 && curve.percent[0] == 8 && curve.smoothing_ms == 2000 &&
            curve.hysteresis == 3 && curve.floor == 5,
        "use: the learned points, the YAML's other settings");
  check(procedure.preview(lead.step) < 0, "use: the session over, nothing shown");
  procedure.use({});
  check(procedure.curve().lux[0] == 10, "use: nothing kept, the YAML's curve");

  // Without a YAML curve: two points needed, then the default settings
  LightProcedure bare{AutoBrightness()};
  bare.use({});
  Lead lead2(bare);
  bare.begin(StepContext());
  lead2.run(300);
  check(lead2.live.at("brightness") == "100" && lead2.live.at("points") == "-", "bare: full brightness, no point");
  bare.on_command(0, "brightness", "70");
  bare.on_command(0, "keep", "press");
  check(!bare.ready(0), "bare: one point is not a curve");
  lead2.run(4);
  check(lead2.live.at("brightness") == "70", "bare: one point, the curve flat");
  bare.on_command(0, "brightness", "15");
  bare.on_command(0, "keep", "press");
  check(bare.ready(0), "bare: two points");
  bare.use(bare.result());
  check(bare.curve().count == 2 && bare.curve().smoothing_ms == 10000 && bare.curve().hysteresis == 5,
        "bare: the learned curve, the default settings");
  bare.use({{"points", "5:10"}});
  check(bare.curve().count == 0, "bare: a single point kept is not taken");
}

void test_extension() {
  Params params;
  params["curve"] = "10:20,1000:90;0;0;0";
  LightExtension extension(params);
  extension.setup()->use({});
  StepContext context;
  context.present = capability_bit(Capability::LIGHT);
  context.sensed.lux = context.raw.lux = 1000;
  StepRequests requests;
  context.step = 1;
  extension.on_step(context, requests);
  check(std::fabs(requests.brightness_limit - 90) < 0.01f, "extension: the YAML curve");
  extension.setup()->use({{"points", "10:5,1000:40"}});
  requests = StepRequests();
  context.step = 2;
  extension.on_step(context, requests);
  check(std::fabs(requests.brightness_limit - 40) < 0.01f, "extension: the learned curve, at once");
  // A session: the slider, not the curve
  extension.setup()->begin(context);
  extension.setup()->on_command(0, "brightness", "65");
  SetupValues live;
  context.step = 3;
  extension.setup()->on_step(0, context, live);
  requests = StepRequests();
  extension.on_step(context, requests);
  check(std::fabs(requests.brightness_limit - 65) < 0.01f, "extension: the slider shown during a session");
  context.step = 4;  // the controller no longer leads the session (ended without use): the curve again
  requests = StepRequests();
  extension.on_step(context, requests);
  check(std::fabs(requests.brightness_limit - 40) < 0.01f, "extension: the curve once the session is not led");
}

}  // namespace

int main() {
  test_points();
  test_procedure();
  test_extension();
  std::printf("light setup: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}

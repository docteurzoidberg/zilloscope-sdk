#!/usr/bin/env python3
"""Creates the skeleton of a new display project in projects/<name>/: everything the core needs to validate it, build
its simulator and its mirror, and show it in Home Assistant through its simulator, before any real screen is drawn.

    tools/new_display.py <name> --size 64x32 [--title "Mega Zillo"] [--dry-run] [--root <folder>]

Created (nothing is overwritten; the command stops if projects/<name>/ exists):
- esphome/components/<name>_screens/: <name>_screen_placeholder/, one screen type for every slot (<name>_placeholder: its
  label, a colour, the status line, a dot drawn by the step's generator), and <name>_screen_notification/; to be
  replaced by the project's own drawings, a component each;
- esphome/components/<name>_views/<name>_view_clock/: the clock mode's view, to be drawn too;
- esphome/components/<name>_effects/<name>_effect_gradient/: one example effect, with its icon and its test;
  each of these components has its code and its options, for this size only, and the device compiles only those its YAML
  names;
- esphome/devices/<name>.yaml: the shared YAML (screens, modes clock, effects and paint, the entities of the dashboard);
- esphome/devices/<name>.simulator.json: free ports for the simulator (page, ESPHome API, E1.31) and its own MAC (Home
  Assistant tells its ESPHome devices apart by it), mDNS off;
- CLAUDE.md and README.md of the project.

Not created: the hardware YAML (<name>-<chip>.yaml, which includes the shared one through packages), the Home
Assistant dashboard, the add-on's entry: see the skill new-display.
"""
import argparse
import json
import os
import re
import shutil
import sys
from pathlib import Path

import zstool
from zstool import ROOT

NAME = re.compile(r"^[a-z][a-z0-9_]{1,30}$")
# The name is also a C++ namespace: not one of C++'s keywords (nor an alternative token).
CPP_KEYWORDS = set("""alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t
char32_t class compl concept const consteval constexpr constinit const_cast continue co_await co_return co_yield
decltype default delete do double dynamic_cast else enum explicit export extern false float for friend goto if inline
int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private protected public register
reinterpret_cast requires return short signed sizeof static static_assert static_cast struct switch template this
thread_local throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while xor
xor_eq std""".split())
# The title goes into YAML strings and Python docstrings as it is: printable, without quotes or backslashes.
TITLE = re.compile(r"""^[^"\\`\x00-\x1f\x7f]{1,40}$""")

PLACEHOLDER_INIT = '''"""@NAME@_placeholder: one screen for every slot, made by tools/new_display.py until the project has
its own, one component per screen (@NAME@_screens/@NAME@_screen_<name>/). For @W@ x @H@.

label: the text drawn.
color: the background, as 0xRRGGBB.
duration_ms: how long the splash lasts."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen(
    "@NAME@_placeholder", "@NS@::register_placeholder_screen", sizes=registry.exactly(@W@, @H@),
    schema=cv.Schema({
        cv.Optional("label"): cv.string_strict,
        cv.Optional("color"): cv.hex_uint32_t,
        cv.Optional("duration_ms"): cv.positive_int,
    }))
'''

PLACEHOLDER_H = '''#pragma once
// One screen for every slot: its label, its colour, the status line given by the controller, a dot placed by the step's
// generator. Stateless: each frame is a function of the step's context, as on every mirror.
#include <cstdint>
#include <string>

#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace @NS@ {

class PlaceholderScreen : public zilloscope::Screen {
 public:
  explicit PlaceholderScreen(const zilloscope::Params &params);
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
  uint32_t duration_ms() const override { return duration_ms_; }

 private:
  zilloscope::Rgb color_;
  uint32_t duration_ms_;
  std::string label_;
};

// Adds the "@NAME@_placeholder" screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_placeholder_screen(zilloscope::Registry &registry);

}  // namespace @NS@
'''

PLACEHOLDER_CPP = '''#include "placeholder.h"

#include "../zilloscope_fonts/fonts.h"

namespace @NS@ {

using namespace zilloscope;

PlaceholderScreen::PlaceholderScreen(const Params &params)
    : color_(Rgb::hex(param_color(params, "color", 0x101010))),
      duration_ms_(uint32_t(param_int(params, "duration_ms", 0))),
      label_(param_text(params, "label", "SCREEN")) {}

void PlaceholderScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear(color_);
  const int x = canvas.width() / 2, y = canvas.height() / 2 - 8;
  canvas.text(x, y, fonts::HUD_5, label_.c_str(), Rgb::hex(0xffffff), 1, Align::CENTER);
  canvas.text(x, y + 9, fonts::HUD_5, ctx.status, Rgb::hex(0xc0c0c0), 1, Align::CENTER);
  if (ctx.progress > 0)  // the OTA's progress, along the bottom edge
    canvas.hline(0, canvas.height() - 1, int(ctx.progress * float(canvas.width())), Rgb::hex(0x40ff40));
  const int dot_x = int(ctx.rng.next() % uint32_t(canvas.width()));  // one draw per statement: their order is fixed
  const int dot_y = int(ctx.rng.next() % uint32_t(canvas.height()));
  canvas.set(dot_x, dot_y, Rgb::hex(0xffffff));
}

// add<C>: C built from its options when it takes them (C(params)), else with none.
void register_placeholder_screen(Registry &registry) {
  registry.screens().add<PlaceholderScreen>("@NAME@_placeholder");
}

}  // namespace @NS@
'''

NOTIFICATION_INIT = '''"""@NAME@_notification: the notifications, their text alone, made by tools/new_display.py: to be drawn.
For @W@ x @H@."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_notification("@NAME@_notification", "@NS@::register_notification_screen",
                               sizes=registry.exactly(@W@, @H@))
'''

NOTIFICATION_H = '''#pragma once
// The notifications: their text, centred, for 5 s or their own timeout.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace @NS@ {

class NotificationScreen : public zilloscope::NotificationScreen {
 public:
  bool render(zilloscope::Canvas &canvas, const zilloscope::Notification &notification,
              const zilloscope::ScreenContext &ctx) override;
};

// Adds the "@NAME@_notification" notification screen type to the registry (called by the generated configuration when
// the YAML uses it).
void register_notification_screen(zilloscope::Registry &registry);

}  // namespace @NS@
'''

NOTIFICATION_CPP = '''#include "notification.h"

#include "../zilloscope_fonts/fonts.h"

namespace @NS@ {

using namespace zilloscope;

bool NotificationScreen::render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) {
  canvas.clear(Rgb::hex(0x000040));
  canvas.text(canvas.width() / 2, canvas.height() / 2 - 4, fonts::HUD_5, notification.text.c_str(), Rgb::hex(0xffffff), 1,
              Align::CENTER);
  return ctx.elapsed_ms < (notification.timeout_ms ? notification.timeout_ms : 5000);
}

void register_notification_screen(Registry &registry) {
  registry.notifications().add<NotificationScreen>("@NAME@_notification");
}

}  // namespace @NS@
'''

CLOCK_INIT = '''"""@NAME@_clock: the clock mode's view, the hours and the minutes; made by tools/new_display.py, to be
drawn. For @W@ x @H@."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_view("clock", "@NAME@_clock", "@NS@::register_clock_view", sizes=registry.exactly(@W@, @H@))
'''

CLOCK_H = '''#pragma once
// The clock mode's view: the hours and the minutes.
#include "../zilloscope/registry.h"
#include "../zilloscope_mode_clock/clock_mode.h"

namespace @NS@ {

class ClockView : public zilloscope::ClockView {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::WallClock &clock,
              const zilloscope::ViewContext &ctx) override;
};

// Adds the "@NAME@_clock" view type to the registry (called by the generated configuration when the YAML uses it).
void register_clock_view(zilloscope::Registry &registry);

}  // namespace @NS@
'''

CLOCK_CPP = '''#include "clock_view.h"

#include <cstdio>

#include "../zilloscope_fonts/fonts.h"

namespace @NS@ {

using namespace zilloscope;

void ClockView::render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) {
  canvas.clear();
  char text[12];
  std::snprintf(text, sizeof(text), "%02d:%02d", int(clock.hour), int(clock.minute));
  canvas.text(canvas.width() / 2, canvas.height() / 2 - 4, fonts::HUD_5, clock.valid ? text : "--:--",
              Rgb::hex(0xffffff), 1, Align::CENTER);
}

void register_clock_view(Registry &registry) {
  registry.views<zilloscope::ClockView>().add<ClockView>("@NAME@_clock");
}

}  // namespace @NS@
'''

GRADIENT_INIT = '''"""gradient: a rainbow sliding diagonally, the example made by tools/new_display.py. For @W@ x @H@.

speed: pace of the colours, 1 = a turn of them every 10 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("gradient", "@NS@::register_gradient", sizes=registry.exactly(@W@, @H@),
                         icon="mdi:gradient-horizontal", schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
'''

GRADIENT_H = '''#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace @NS@ {

// A rainbow sliding diagonally. Stateless: each frame is a function of the time since the effect started, so a late
// mirror draws the same pixels. Option: speed.
class GradientEffect : public zilloscope::Effect {
 public:
  explicit GradientEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "gradient"; }
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
};

// Adds the "gradient" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_gradient(zilloscope::Registry &registry);

}  // namespace @NS@
'''

GRADIENT_CPP = '''#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "gradient.h"
#include "../zilloscope_fx/pen.h"

namespace @NS@ {

using namespace zilloscope;
using Pen = fx::Pen<@W@, @H@>;  // the core's pen of pixel art, at this display's size

void GradientEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, Rng &rng) {
  constexpr int kSpan = Pen::kWidth + Pen::kHeight;
  const int shift = fx::turn(pace_.at(elapsed_ms), 10000);
  Pen pen(canvas.data());  // straight on the canvas's bytes
  for (int y = 0; y < Pen::kHeight; y++) {
    uint8_t *q = pen.row(y);
    for (int x = 0; x < Pen::kWidth; x++, q += 3)
      Pen::write(q, hsv(uint8_t((x + y) * 256 / kSpan + shift), 255, 255));
  }
}

void register_gradient(Registry &registry) { registry.effects().add<GradientEffect>("gradient"); }

}  // namespace @NS@
'''

GRADIENT_TEST = '''// The gradient of @TITLE@ (../gradient.h): a frame drawn alone, at any time, is the one drawn after all
// the frames before it. Sped up too: its time times `speed` passes 2^32 ms within the 30 days.
#include "../gradient.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(@W@, @H@);
  stateless("gradient", @W@ * @H@, [] { return @NS@::GradientEffect({}); });
  stateless("gradient speed 4", @W@ * @H@, [] { return @NS@::GradientEffect({{"speed", "4"}}); });
  return stateless.failures() ? 1 : 0;
}
'''

SHARED_YAML = '''# @TITLE@ on the zilloscope core: what the device and its simulator share (screens, modes, effects, names seen by
# Home Assistant). Made by tools/new_display.py; the hardware goes in its own file (e.g. @NAME@-esp32.yaml), which
# includes this one through packages. The screens are placeholders (components/@NAME@_screens/).
external_components:
  - source: { type: local, path: ../../../../components }  # the core (root of the repository)
  - source: { type: local, path: ../components/@NAME@_screens }  # the screens, @NAME@_screen_<name>
  - source: { type: local, path: ../components/@NAME@_views }    # the views of the modes, @NAME@_view_<name>
  - source: { type: local, path: ../components/@NAME@_effects }  # the effects, @NAME@_effect_<type>

zilloscope:
  project: @NAME@
  display_id: matrix
  time_id: ha_time
  width: @W@
  height: @H@
  default_mode: clock
  screens:
    splash: { type: @NAME@_placeholder, label: "@LABEL@", color: 0x001020, duration_ms: 3000 }
    waiting: { type: @NAME@_placeholder, label: WAITING, color: 0x100800 }
    notification: @NAME@_notification
    ota: { type: @NAME@_placeholder, label: OTA, color: 0x000010 }
    stream_waiting: { type: @NAME@_placeholder, label: E1.31 }
    stream_remote: { type: @NAME@_placeholder, label: LIVE, color: 0x100000 }
    offline: { type: @NAME@_placeholder, label: "OFF", color: 0x080808 }
  # Watts at full white, for the power estimate: LED count x 60 mA x 5 V for WS2812 (to be measured).
  full_white_watts: @WATTS@
  display_state_sensor:
    name: Display state
  display_notification_sensor:
    name: Display notification
  mode_sensor:
    name: Mode
  effect_sensor:
    name: Effect
  display_switch:
    name: Display
  brightness_number:
    name: Brightness
  notification_type:
    name: Notification type
  notification_text:
    name: Notification text
  notification_button:
    name: Send notification

zilloscope_mode:
  - platform: zilloscope_mode_clock
    name: clock
    view: @NAME@_clock
  - platform: zilloscope_mode_effects
    name: effects
  - platform: zilloscope_mode_paint
    name: paint  # drawn from the display's web page

# The paint extension: the paint mode above, the Paint tab of the page, its entities and services
# (components/zilloscope_paint/__init__.py).
zilloscope_paint:
  clear_button:
    name: Clear drawing
  image_count_sensor:
    name: Paint images

# The display's own web page (http://<display>/); ESPHome's interface in a tab. On the device, set
# power_save_mode: none in the hardware's wifi: block (the page's latency); the hardware YAML may add
# brightness_light, mirror, gallery and storage (components/zilloscope_web/__init__.py).
zilloscope_web:

zilloscope_effects:
  - gradient: { name: gradient }
'''

CLAUDE_MD = '''# @TITLE@: instructions for Claude

Display project, @W@ × @H@, on the zilloscope core (`CLAUDE.md` at the root of the repository: its rules apply here).
Skeleton made by `tools/new_display.py` (skill `new-display`).

- Screens, views and effects of this size, a component each (namespace `@NS@`): its code, its options (`__init__.py`,
  with an effect's icon), its tests (`tests/`). In `esphome/components/`: `@NAME@_screens/@NAME@_screen_<name>/`,
  `@NAME@_views/@NAME@_view_<name>/`, `@NAME@_effects/@NAME@_effect_<type>/`.
- YAML shared by the device and the simulator: `esphome/devices/@NAME@.yaml`; the hardware in a separate file.
- Simulator: skill `simulator` (`tools/simulator.py @NAME@ build`, `run`, `test`); ports in
  `esphome/devices/@NAME@.simulator.json`.
- Effects: skill `new-effect`, and the core's sheet on fast effects, `components/zilloscope_fx/PERFORMANCE.md`, read
  before designing one (what costs on the ESP32, how to make it cheaper, the measurement on the display's chip).
- Language: as the root's `CLAUDE.md` says.
'''

README_MD = '''# @TITLE@

A @W@ × @H@ display on the zilloscope core. Skeleton made by `tools/new_display.py`: the screens are placeholders (one
type, `@NAME@_placeholder`, for every slot), a single example effect (`gradient`).

| Folder | Content |
|---|---|
| `esphome/components/@NAME@_screens/@NAME@_screen_<name>/` | a screen (one per slot) or the notifications' one, in a component of its own: its code, its options (`__init__.py`), its tests (`tests/`) |
| `esphome/components/@NAME@_views/@NAME@_view_<name>/` | the view of a mode, the same way |
| `esphome/components/@NAME@_effects/@NAME@_effect_<type>/` | an effect, the same way, with its icon |
| `esphome/devices/@NAME@.yaml` | shared YAML: screens, modes, effects, entities seen by Home Assistant |
| `esphome/devices/@NAME@.simulator.json` | ports of the simulator, mDNS, look of the LEDs |

To do: draw the screens, add the effects, write the hardware's YAML, then the Home Assistant dashboard and the add-on's
entry (skill `new-display`).
'''


def used_ports(root: Path = ROOT):
    files = list(root.glob("projects/*/esphome/devices/*.simulator.json")) + list(
        root.glob("tests/esphome/devices/*.simulator.json"))
    ports = {"port": [], "api_port": [], "e131_port": [], "web_port": [], "mac": []}
    for path in files:
        data = json.loads(path.read_text(encoding="utf-8"))
        for key in ("port", "api_port", "e131_port"):
            if key in data:
                ports[key].append(int(data[key]))
        if "port" in data:  # the display's own page: port + 10 unless set (web/simulator/server/main.ts)
            ports["web_port"].append(int(data.get("web_port", int(data["port"]) + 10)))
        # The simulator's MAC identifies it in Home Assistant: 02:5A:53:00:00:01 when absent (sim/port/sim.cpp).
        ports["mac"].append(int(data.get("mac", "02:5A:53:00:00:01").replace(":", ""), 16))
    return ports


def free_page_port(ports: dict) -> int:
    """The simulator page's port: after the others, and its web page's (port + 10) free too"""
    taken = set(ports["port"]) | set(ports["web_port"]) | set(ports["api_port"])
    port = max(ports["port"] or [8770]) + 1
    while port in taken or port + 10 in taken:
        port += 1
    return port


def main():
    zstool.start(sys.argv, host=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("name", help="project name: lower case, digits, underscores (also the ESPHome name)")
    parser.add_argument("--size", required=True, help="WIDTHxHEIGHT in pixels, e.g. 64x32")
    parser.add_argument("--title", help="display name in the documents (default: the name, capitalised)")
    parser.add_argument("--dry-run", action="store_true", help="list the files, write nothing")
    parser.add_argument("--root", type=Path, default=ROOT, help=argparse.SUPPRESS)  # the tests: another repository
    args = parser.parse_args()
    root = args.root.resolve()

    name = args.name
    if not NAME.match(name) or name in ("testbed", "zilloscope") or name.startswith("zilloscope"):
        sys.exit(f"'{name}': expected lower case letters, digits and underscores, not a core name")
    if name in CPP_KEYWORDS:
        sys.exit(f"'{name}': a C++ keyword, and the name is the project's C++ namespace")
    size = re.fullmatch(r"(\d+)x(\d+)", args.size)
    if not size or not all(1 <= int(v) <= 1024 for v in size.groups()):
        sys.exit(f"'{args.size}': expected WIDTHxHEIGHT, e.g. 64x32")
    width, height = (int(v) for v in size.groups())
    title = args.title or name.replace("_", " ").title()
    if not TITLE.match(title):
        sys.exit(f"--title {title!r}: 1 to 40 printable characters, without double quotes, backquotes or backslashes")
    project = root / "projects" / name
    if project.exists():
        sys.exit(f"{project} exists: nothing written")

    ports = used_ports(root)
    simulator = {
        "port": free_page_port(ports),
        "api_port": max(ports["api_port"] or [6054]) + 1,
        "e131_port": max(ports["e131_port"] or [5558]) + 10,
        "mdns": False,
        "mac": ":".join(f"{max(ports['mac'] or [0x025A53000001]) + 1:012X}"[i:i + 2] for i in range(0, 12, 2)),
    }
    values = {
        "@NAME@": name,
        "@NS@": name,
        "@TITLE@": title,
        "@W@": str(width),
        "@H@": str(height),
        "@LABEL@": title.upper()[:12],
        "@WATTS@": str(round(width * height * 0.06 * 5)),
    }

    def fill(template):
        for key, value in values.items():
            template = template.replace(key, value)
        return template

    components = project / "esphome" / "components"
    placeholder = components / f"{name}_screens" / f"{name}_screen_placeholder"
    notification = components / f"{name}_screens" / f"{name}_screen_notification"
    clock = components / f"{name}_views" / f"{name}_view_clock"
    gradient = components / f"{name}_effects" / f"{name}_effect_gradient"
    files = {
        placeholder / "__init__.py": PLACEHOLDER_INIT,
        placeholder / "placeholder.h": PLACEHOLDER_H,
        placeholder / "placeholder.cpp": PLACEHOLDER_CPP,
        notification / "__init__.py": NOTIFICATION_INIT,
        notification / "notification.h": NOTIFICATION_H,
        notification / "notification.cpp": NOTIFICATION_CPP,
        clock / "__init__.py": CLOCK_INIT,
        clock / "clock_view.h": CLOCK_H,
        clock / "clock_view.cpp": CLOCK_CPP,
        gradient / "__init__.py": GRADIENT_INIT,
        gradient / "gradient.h": GRADIENT_H,
        gradient / "gradient.cpp": GRADIENT_CPP,
        gradient / "tests" / "gradient_test.cpp": GRADIENT_TEST,
        project / "esphome" / "devices" / f"{name}.yaml": SHARED_YAML,
        project / "esphome" / "devices" / f"{name}.simulator.json": json.dumps(simulator, indent=2) + "\n",
        project / "CLAUDE.md": CLAUDE_MD,
        project / "README.md": README_MD,
    }
    # Written into a folder of its own, renamed at the end: a failure halfway leaves no partial project behind
    staging = project.with_name(f".{name}.partial")
    if not args.dry_run:
        shutil.rmtree(staging, ignore_errors=True)
    try:
        for path, template in files.items():
            print(f"{'would write' if args.dry_run else 'write'} {path.relative_to(root)}")
            if not args.dry_run:
                target = staging / path.relative_to(project)
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(fill(template), encoding="utf-8", newline="\n")
        if not args.dry_run:
            os.replace(staging, project)
    finally:
        shutil.rmtree(staging, ignore_errors=True)
    print(f"{name}: {width} x {height}, simulator page {simulator['port']}, API {simulator['api_port']}, "
          f"E1.31 {simulator['e131_port']}, MAC {simulator['mac']}, mDNS off")
    if not args.dry_run:
        print(f"next: tools/simulator.py {name} build")


if __name__ == "__main__":
    main()

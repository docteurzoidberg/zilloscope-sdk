# Architecture

A map of the repository, and where a new thing goes. The details are in the developer guide of
[zilloscope-docs](https://github.com/docteurzoidberg/zilloscope-docs) (`dev/architecture/`, `dev/custom/`); what the
system guarantees, and what checks it, is in [SPECS.md](SPECS.md).

## The layers

```
                 Python declarations (components/*/__init__.py, registry.py)
                 types, extensions, capabilities, their entities, services, tabs
                       │                                   │
             ESPHome codegen (main.cpp)            tools/gen_config.py
                       │                       (zilloscope_config.h, config.json)
                       ▼                                   ▼
  ┌──────────────────────────────────────────────────────────────────────────┐
  │ the core's shared logic, C++17, platform-free (components/*/*.cpp)       │
  │ controller, registry, modes, screens, effects, extensions, web channel  │
  └──────────────────────────────────────────────────────────────────────────┘
        │                      │                         │
  ESPHome binding        the simulator               the mirrors
  (*_esphome.*)          (sim/port, WebAssembly,     (sim/mirror, WebAssembly:
  the device             web/simulator: its API,     the card, the page's
                         its page)                   home tab)
```

- **The shared logic** is built three times from the same files: the firmware, the simulator, the mirrors. It knows
  neither ESPHome, ESP-IDF nor Emscripten.
- **The bindings** (`*_esphome.*`, left out of the WebAssembly build) give it the hardware and ESPHome: the display,
  the time, the preferences, the entities' classes, the HTTP server.
- **The simulator** runs the same controller in Node, answers ESPHome's native API (Home Assistant takes it for a
  device) and serves the display's page; **the mirrors** run it again in a browser from the published state, and
  draw the same pixels.
- **Everything a display is** comes from its YAML through Python: the device gets it from ESPHome's code generation,
  the simulator and the mirrors from `tools/gen_config.py`. Nothing is copied by hand from one side to the other.

## Types and extensions

A component brings two kinds of things to the core, each declared once in its Python:

| It brings | Declared by | Used how |
|---|---|---|
| **types**: screens, notification screens, mode platforms, views, effects | `registry.register_screen`, `register_mode_platform`, `register_view`, `register_effect` | named in the YAML (`zilloscope_mode:`, `zilloscope_effects:`, `screens:`) |
| **an extension**: Home Assistant entities and services, settings, declared settings, rules of the step, a setup assistant, a tab of the display's page, addresses of its web server (`routes=`, answered by `Extension::web_route`: `components/zilloscope/web_route.h`) | `registry.register_extension` (`capability.declare` for a capability) | compiled by its block in the shared YAML; a capability by `zilloscope: capabilities:` and its binding |

**The rule, from now on:** whatever a component brings besides types goes through an extension.

- No entity, service nor tab written by hand, neither in a binding nor in the simulator: the extension declares it
  (`registry.Entity`, `registry.Service`, `registry.Tab`), the core makes it on every platform (`extension.py` on the
  device, the generated tables in the simulator), and the extension's C++ (`zilloscope::Extension`,
  `components/zilloscope/extension.h`) gets the commands and publishes the states.
- **A tab's own view is a module of its component** (`registry.Tab`, `module` and `view`): one JavaScript file, its CSS
  inside, embedded only in a display that has the tab: put in its page when the firmware is built, to be compressed with
  it (`whole_page`, `components/zilloscope_web/__init__.py`), and run when the tab is first opened. Its sources are beside it, in the component: `web/<name>-view.ts` is built as `<name>.js` by
  `npm run embed` in `web/` (`web/embed/modules.ts`), `npm run embed -- <folder>` for a component of another repository.
  A view imports Lit, the look and the icons from `zilloscope/page` (`web/embed/src/page.ts`), which the page shares, and
  `zilloscope/common/...` (`web/common/`). The whole example, with a route: `zilloscope_test_extension`
  (`tests/esphome/components/`).
- **A script a tab's view loads, made when the firmware is built** (`registry.Tab`, `scripts`): a Python function that
  returns its bytes, served at an address of its own (`/zilloscope/tabs/<tab>/<script>.js`). ESPHome's own interface is one, in an
  optional component that only brings a tab (`components/zilloscope_web_original/`): without its block in the device's
  YAML, neither the script nor a link to it is in the firmware.
- **An extension may take the screen in the effects mode** (`Extension::takeover`, `components/zilloscope/takeover.h`): a
  screen of the project instead of the effect, which is not computed meanwhile and starts again after it. The extension
  decides at each step and says what it shows as a short text, in the display state; its implementation, on the mirrors
  too, gives it to the screen. The memory card does it for a long file it receives.
- The core is itself an extension, `core` (`CORE_ENTITIES`, `CORE_SERVICES`, its Home tab), implemented by the
  controller and `core_entities.h`.
- **Capabilities** are extensions bound to hardware (`light`, `mic`, `motion`, `presence`, `rtc`, `sd`,
  `speaker`): enabled in the shared YAML, present at run time through a binding in the hardware YAML. A capability
  enabled but not bound is never present; the simulator and the mirrors register those the display enables.
- **Effects, views and modes use extensions** (`extensions={"motion": registry.REQUIRED}`); they never declare one.
  A required extension the display lacks refuses the YAML; an optional one leaves the type running without it.
- An extension may bring types of its own and depend on another one (`requires=`).
- An extension that needs what only the platform has (a channel, a store, a socket) takes the requests, and the
  platform's object carries them out in the platform's loop: `paint` is the model.

Examples to copy, from the simplest:

| Example | What it shows |
|---|---|
| `tests/esphome/components/zilloscope_test_extension/` | an extension without hardware: entities, a declared setting, a service, a tab, a setup assistant |
| `components/zilloscope_presence/` | a capability: options, rules of the step, its binding |
| `components/zilloscope_paint/` | a complete extension: a mode platform that requires it, a feature of the web channel, entities, services, a tab, the display's images |
| `components/zilloscope/__init__.py` (`CORE_ENTITIES`, `CORE_SERVICES`) | the core's own extension |

Docs: `dev/custom/component-extension` (and `component-effect`, `component-mode`, `component-screen` for the types).

## Packs of assets

The heavy data of a type (an effect's pictures, its sceneries, its tables) is a **pack of assets**: one `.zsp` file in
its component, written by a script of its `art/` through `components/zilloscope/assets.py`, declared with
`register_effect(assets="<type>.zsp")`, read in place by the C++ (`registry.assets().pack("<type>")`,
`components/zilloscope/assets.h`). An effect is the only kind of type that can have one today.

- **The device and the simulator** have the bytes, compiled in once, unless the effect's line in the YAML says
  `assets: sd` (the card, below). A pack's identity (its digest) is in the fingerprint, where its bytes are is not.
- **The mirror modules have not**: they would be in the firmware twice. A mirror asks whoever serves it, when the
  effect starts, for `assets/<name>-<digest>` beside its module: the display, the simulator, or Home Assistant's
  folder of the card. It holds its frame until the pack is there, then draws the device's (`asset_loader.h`,
  `web/common/assets.ts`).
- **A memory card can keep them as files**, `assets/<name>-<digest>.zsp` in the display's folder of the card, read whole
  into the PSRAM, a piece at a time, and checked (`asset_files.h`: the card's task on the device, the card's folder in
  the simulator). `assets: sd` on an effect leaves its bytes out of the firmware, which only expects the pack
  (`registry.assets_on_card`), and compiling writes the files the card needs in `card/` of the build folder.
- **The controller loads them** (`components/zilloscope/controller_assets.cpp`): about 4 MB ahead once the card is in, the
  others when their effect is asked for. The effect shown goes on until the next one's pack is there; the mirrors see
  an ordinary start. Without its pack an effect gives way to the project's `unavailable` screen (as it does without a
  required capability), which gets why and the name of the file (`screen.h`); a project whose effects may lack something
  has to have that screen (`registry.check_unavailable_screen`). The reason is in the display state, for the mirrors.
- **The card's other files** (`components/zilloscope_sd/card_files.h`): folders listed, files read, received by slices,
  renamed, moved, removed, for a file explorer and for what sends files to the display. One code for the card's task and
  the simulator's folder, whose root is the card's: the display's own folder, `zilloscope/`, is in it, hidden unless
  the YAML says `files: all` (`zilloscope: capabilities: sd:`; `none`: nothing shown). The page's Files tab is there while
  the card is; its view is a module of its own (`components/zilloscope_sd/web/`, built as `files.js`). Over HTTP by
  `card_http.h` (`POST /zilloscope/files`, the extension's route), a slice at a time; the client is `web/common/card-files.ts`. So are the packs of
  assets sent, the only files received in the display's own folder: those it expects, read back first. After a firmware
  update, `tools/sd_assets.py <address>` asks what is missing and sends it (the `sd-assets` skill).
- **A long file takes the screen in the effects mode** (`components/zilloscope_sd/card_transfer.h`): the project's `transfer` screen,
  optional, instead of the effect, which starts again after it. An effect and a reception at full speed do not fit together
  on the ESP32.

The example to copy: `tests/esphome/components/zilloscope_test_effect_mosaic/`; a large one: Megazillo's `fighters`.

## Where a new thing goes

| A new… | Goes in | Load first |
|---|---|---|
| effect | a component of its own in its project, `projects/<name>/esphome/components/<name>_effects/<name>_effect_<type>/`: its code, its options, its icon, its tests | skill `new-effect`, `components/zilloscope_fx/PERFORMANCE.md` |
| pictures or tables of an effect, too heavy for its C++ | its pack of assets (above) | skill `new-effect`, `components/zilloscope/assets.h` |
| screen, view of a mode | a component of its own in its project, `projects/<name>/esphome/components/<name>_screens/<name>_screen_<slot>/` or `<name>_views/<name>_view_<name of the view>/`: its code, its options, its tests | `dev/custom/component-screen`, `components/zilloscope_fx/PERFORMANCE.md` |
| mode platform | a component of the core, `zilloscope_mode_<name>`, its view drawn by each project | `dev/custom/component-mode` |
| entity, service, setting, tab | an extension (above) | `dev/custom/component-extension` |
| optional hardware function | a capability: its extension and its binding (`zilloscope_<name>`) | `dev/custom/component-extension` |
| feature of the display's page | a feature of the web channel (its message types in `components/zilloscope_web/protocol.json`), attached by the component that needs it, its tab declared by an extension | `components/zilloscope_web/protocol.h`, `components/zilloscope_paint/paint_feature.h` |
| display | `projects/<name>/`, made by `tools/new_display.py` | skill `new-display` |
| hash, text helper, generic function of maths or of drawing (even for a single effect) | the core's kit, once, after a look at what it already has: `zilloscope/hash.h` (hashes), `zilloscope/value_format.h` (texts: `clock_text`, `upper_text`), `zilloscope/wall_time.h` (the wall clock: ISO dates, the step's Unix time, `step_epoch_ms`), `zilloscope_fx` (the effects' maths and colours, the pen, the frame in floats, the noise, the shared games) and `zilloscope_gfx` (the canvas, the drawings in letters, the whole-number maths), each listed function by function in its `README.md`; never a copy in a project | `components/zilloscope_fx/README.md`, `components/zilloscope_gfx/README.md`, `components/zilloscope_fx/PERFORMANCE.md` |
| binary format read or written (a message, a snapshot, a file, a download), in the core or in `sim/` | `ByteReader`, `ByteWriter`, `ByteStream`, `load_le16` / `load_be32`… and `store_be16` / `store_le32` of `components/zilloscope/bytes.h`, never a reader of its own (but a parser fed byte by byte, `sim/api/frame.cpp`) | `components/zilloscope/bytes.h` |

## The repository

| Folder | What |
|---|---|
| `components/zilloscope/` | the core: controller, registry, extensions, the core's entities and services, the ESPHome binding |
| `components/zilloscope_*` | the core's other components: modes, effects, fonts, drawing kit, web channel, capabilities, paint |
| `projects/<name>/` | a display: its screens, views and effects, its shared and hardware YAML, its simulator settings |
| `sim/`, `web/` | the simulator (WebAssembly and its Node server), the display's page, the Home Assistant card, the mirror |
| `tools/` | the Python tools: builds, simulators, tests, code generation, new display, copies to Home Assistant |
| `addon/` | the Home Assistant add-on "Zilloscope Cast": E1.31 relay, DLNA casting |
| `integrations/<name>/` | the Home Assistant integrations, named `zilloscope-<name>` (domain `zilloscope_<name>`): `zilloscope-flights`, the aircraft around the home |
| `tests/` | native tests, the tools' tests, shared vectors, the test display (`testbed`, with an effect in a component of its own, `zilloscope_test_effect_ripple`: its code, its options, its icon, its tests; and one with a pack of assets, `zilloscope_test_effect_mosaic`), the reference lists |

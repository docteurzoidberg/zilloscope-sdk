<a href="https://docteurzoidberg.github.io/zilloscope-docs/">
  <img src="https://docteurzoidberg.github.io/zilloscope-docs/social-card-en.png"
       alt="Zilloscope: LED matrix displays for Home Assistant, built on ESPHome" width="100%">
</a>

<h1 align="center">Zilloscope SDK</h1>

<p align="center">
  <b>LED matrix displays for Home Assistant, built on ESPHome.</b><br>
  Clocks, weather, animated effects and notifications on your wall, driven by your automations.
</p>

<h3 align="center">
  📖 <a href="https://docteurzoidberg.github.io/zilloscope-docs/">Read the documentation</a>
  &nbsp;·&nbsp;
  <a href="https://docteurzoidberg.github.io/zilloscope-docs/fr/">Lire la documentation en français</a>
</h3>

<p align="center">
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue"></a>
  <img alt="C++17" src="https://img.shields.io/badge/core-C%2B%2B17-informational">
  <img alt="Simulator in WebAssembly" src="https://img.shields.io/badge/simulator-WebAssembly-blueviolet">
</p>

---

## See it

Megazillo (192 × 64), recorded from the simulator, which draws the same pixels as the device and the Home Assistant
card.

<table>
  <tr>
    <td width="33%"><img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/views/clock.webp" alt="Clock view"></td>
    <td width="33%"><img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/views/weather.webp" alt="Weather view"></td>
    <td width="33%"><img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/notifications/doorbell-en.webp" alt="Doorbell notification"></td>
  </tr>
  <tr>
    <td align="center"><b>Clock</b></td>
    <td align="center"><b>Weather</b></td>
    <td align="center"><b>Notifications</b></td>
  </tr>
  <tr>
    <td><img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/effects/fire.webp" alt="Fire effect"></td>
    <td><img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/effects/aurora.webp" alt="Aurora effect"></td>
    <td><img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/effects/warp.webp" alt="Warp effect"></td>
  </tr>
  <tr>
    <td align="center"><b>Fire</b></td>
    <td align="center"><b>Aurora</b></td>
    <td align="center"><b>Warp</b></td>
  </tr>
</table>

## What's inside

One repository for the whole family: the shared **core**, and the display **projects** built on it.

- 🖥️ **On the display**: clock, weather and effect modes, about ten animated effects, timed and queued
  notifications, E1.31 (sACN) streaming with source priorities, start, OTA and offline screens.
- 🏠 **With Home Assistant**: a native ESPHome device (entities and services), a dashboard card that mirrors the
  display live, and the **Zilloscope Cast** add-on (DLNA casting from a phone, E1.31 relay).
- 🛠️ **To build your own**: a WebAssembly simulator that draws the same pixels as the device, screens and effects
  as C++ components, any size of WS2812 or HUB75 panel, and Python tools for Linux and Windows.
- 🤖 **With your coding agent**: `/setup` in Claude Code writes skills fitted to your machine: a new display, the
  simulator, the card, the add-on.

## The displays

| | Display | Matrix | Hardware |
|---|---|---|---|
| <img src="https://docteurzoidberg.github.io/zilloscope-docs/media/megazillo/home/matrix.webp" width="240" alt="Megazillo"> | **[Megazillo](projects/megazillo/)** | 192 × 64 | HUB75 panels, ESP32-S3 |
| <img src="https://docteurzoidberg.github.io/zilloscope-docs/media/zillominee/cover.webp" width="140" alt="Zillominee"> | **[Zillominee](projects/zillominee/)** | 35 × 25 | WS2812 LEDs, ESP32 |

**Zilloscope** is the name of the family and of the shared core, not of a display: each display is a project in
`projects/<name>/`, with its own screens, animations, YAML and hardware.

## Quick start

Try a display in your browser, no hardware needed:

```sh
git clone https://github.com/docteurzoidberg/zilloscope-sdk.git
cd zilloscope-sdk
python3 tools/doctor.py                    # what this machine has, and what is missing
python3 tools/simulator.py megazillo build
python3 tools/simulator.py megazillo run   # prints the page's address
```

Then follow the [documentation](https://docteurzoidberg.github.io/zilloscope-docs/) to add it to Home Assistant,
flash a real display, or create your own.

Settings of your installation (addresses of Home Assistant and of the PC, its Samba share): copy `.env.example` to
`.env` (out of git) and put your values in it.

## Working with Claude Code

Run `/setup` the first time: it surveys the machine, asks a few questions, then writes `.env` and the skills that
fit it.

| Skill | Role |
|---|---|
| `simulator` | build, run and test the simulators (`tools/simulator.py`) |
| `card-deploy` | copy the card and the mirror modules to Home Assistant (`tools/deploy_card.py`) |
| `cast-addon` | build and deploy the add-on again, add a display to its options |
| `new-display` | create a display project (`tools/new_display.py`) and take it all the way to Home Assistant |

## For contributors

<details>
<summary><b>Repository layout</b></summary>

```
components/        ESPHome core: controller, modes (clock, weather, effects), fonts, graphics kit, binding
sim/  web/         simulator (WebAssembly + Node server), page, HA card, mirror
tools/             Python tools: machine check, builds, simulators, tests, fonts, new display, copy of the card
                   and of the add-on to HA, /setup
addon/             Home Assistant add-on "Zilloscope Cast": E1.31 relay and DLNA casting, several displays
tests/             native tests, tests of the tools (tools/), the core's test display (testbed, 192 x 64)
docker/            the image of the build tools, if /setup chooses it (ZS_TOOLCHAIN=docker)
.claude/           the /setup skill, and the templates of the skills it produces for each machine (setup/templates/)
projects/
  zillominee/      35 x 25, WS2812
  megazillo/       192 x 64, HUB75 (taken from Megazillo's original repository, which keeps the hardware)
build/             everything built or generated (out of git): WebAssembly, card, add-on, firmware, dashboards
```

</details>

<details>
<summary><b>Tests</b></summary>

```sh
python3 tools/run_tests.py           # tools and native tests
(cd web && npm run test:mirror)      # mirrors
(cd addon && cargo test)             # relay and casting
```

</details>

<details>
<summary><b>Conventions</b></summary>

- Prefix of the core in the code: `zilloscope` (`namespace zilloscope`, YAML block `zilloscope:`, components
  `zilloscope_*`, card `custom:zilloscope-card`).
- Code, identifiers, comments, file names, commit messages and READMEs in English.
- The documentation's sources are in the separate repository
  [zilloscope-docs](https://github.com/docteurzoidberg/zilloscope-docs): place it next to this one to update it
  along with the code.

</details>

## Related

- [pixel-cast](https://github.com/docteurzoidberg/pixel-cast) sends test patterns, pictures, GIFs and videos over
  E1.31 (sACN), to try the simulators, the relay and the displays.

## License

[MIT](LICENSE), except the fonts of `assets/fonts/` and their conversions in `components/zilloscope_fonts/`, which
each keep their own license (see `assets/fonts/README.md`): SIL OFL 1.1 for Press Start 2P and 8-bit HUD, Creative
Commons BY-NC-ND 3.0 (non-commercial use) for pixelmix.

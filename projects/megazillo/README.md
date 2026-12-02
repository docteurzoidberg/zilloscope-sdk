# Megazillo

A 192 × 64 wall display (6 HUB75 panels of 64 × 32, P2.5, a Waveshare ESP32-S3-RGB-Matrix board) on the zilloscope
core. Code taken on 2026-11-27 from Megazillo's original repository (commit `41971da`, repository still to be
published) and rewritten in the core's format: same drawings, same effects, same entity names. Without the git
history, which stays in the original repository; the hardware (Blender enclosure, printing, datasheets, PDF sources)
and the studies stay there too.

| Folder | Content |
|---|---|
| `esphome/components/megazillo_screens/` | one core screen per file: `splash` (the falling title), `waiting` (the radar), `notification`, `ota_stream` (OTA with its progress, waiting for and live stream), `offline`; views `clock_view` and `weather_view` (with `weather_icons`); the shared look in `style.h`; registration in `screens.cpp` |
| `esphome/components/megazillo_effects/` | the 10 effect types (`fire` with `block: 1, 2 or 4`); `palette.h`, the legacy Zillominee palette, the project's own |
| `esphome/devices/megazillo.yaml` | shared YAML: screens, modes `clock`, `weather`, `effects`, the 12 effects under their original names, entities |
| `esphome/devices/megazillo-waveshare.yaml` | hardware: ESP32-S3, octal PSRAM, `hub75`, Wi-Fi, API, OTA, time, diagnostics (device only) |
| `esphome/devices/megazillo.simulator.json` | simulator: page 8773, E1.31 5588; the identity of the former simulator, which HA knows ("Megazillo Simulator": API 6054, MAC `02:4D:5A:00:00:01`, mDNS) |
| `home-assistant/` | `dashboard.py` writes `build/dashboards/megazillo.yaml` (out of git, addresses taken from the root's `.env`; labels in the language of `--lang` or `ZS_LANG`), HA's "Megazillo" dashboard (`/lovelace-tests`): the `zilloscope-card` card (`device: Megazillo Simulator`, relay `/ws/megazillo_sim`), commands, modes, effects |
| `tests/witness/` | `scenario.txt` and `megazillo-port.witness`, the port's witness |

## Witness

`tools/run_tests.py` replays the scenario (5,305 steps) on the core's controller (`tests/witness_test.cpp`, configured
by `megazillo.yaml`) and compares each frame with `megazillo-port.witness`: any difference fails the test.
After a deliberate change of a drawing: `tools/run_tests.py --record-witness`. The rendering did not have to stay
identical to the former firmware's (decision of 2026-11-27). Moving to the core, 17 sections of the scenario moved
away from it. The witness recorded on the former firmware, `megazillo.witness`, was used to list them; it was removed
on 2026-11-29 and stays in the git history. The differences:

| Sections | Cause |
|---|---|
| boot (`boot_syncing`, `boot_starting`, `splash`) | the core's order: the title first, then the radar if it has to wait |
| `effect_snow`, `effect_aliens`, `effect_sunset` | the core's sine table written out (Megazillo computed it in float); checked: identical with the former computation |
| `effect_aurora` | the same table, and the curtains' attenuation written out instead of `std::exp` |
| weather icons (`weather_sunny`, `partlycloudy`, `rainy`, `pouring`, `snowy`, `lightning_rainy`, `fog`) | `fx::sin_phase` / `cos_phase` instead of `std::sin` / `std::cos` |
| `weather_unavailable`, and the weather of `stream_terminated` | the core's weather mode reads "unavailable" as missing: "--" instead of "UNAVAILABLE" |
| `ota` | the screen shows the progress and the result the core gives it (`UPDATED`, `FAILED`) |

No more calls to `std::sin`, `std::cos` or `std::exp`: the ESP32 and the WebAssembly mirrors compute the same pixels.

## A mirror joining late

`tests/join_test.cpp` (`tools/run_tests.py`) runs each effect 4,000 steps on the device, then has a fresh mirror
follow it: it must draw the same pixels. Nine of the twelve keep a state longer than the controller replays to a late
mirror (a random draw at each step, or a position summed since the start): `fire`, `fire_fine`, `fire_coarse`,
`bubbles`, `snow`, `matrix`, `trees`, `aliens`, `warp`. A card opened while one of them runs shows another scene than
the display, for as long as the effect lasts. They are listed as known to diverge in `JOINS` of `tools/run_tests.py`,
until they are made deterministic; the test fails as soon as one draws the same, to take it off the list.

## In Home Assistant

- **Simulator**: an ESPHome device "Megazillo Simulator" (name, MAC and port from
  `esphome/devices/megazillo.simulator.json`): entities `*.megazillo_simulator_*`, services `esphome.megazillo_sim_*`.
- **Card**: `custom:zilloscope-card` and the mirror module `megazillo.js` (`tools/deploy_card.py`).
- **"Zilloscope Cast" add-on**: one entry per display in `displays`, for example `Megazillo` (universes 1 to 73) and
  `Megazillo Sim` (the simulator, E1.31 port 5588 of the PC); one DLNA player for each.

## To do

- The real device's view in `dashboard.py`, once the firmware is on the Waveshare board (compiling and flashing only
  on request).

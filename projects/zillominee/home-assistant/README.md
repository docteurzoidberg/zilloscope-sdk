# Home Assistant: the Zillominee

What goes into Home Assistant for the Zillominee.

| File | Content |
|---|---|
| `dashboard.py` | writes `build/dashboards/zillominee.yaml` at the root of the repository (or JSON with `--json`; labels in English or in French: `--lang`, else the `ZS_LANG` key of `.env`): the "Zillominee" dashboard, modelled on Megazillo's, with a view for the device then one for the simulator, made from the same template; the effects and the entities' IDs (made of the names the YAML gives them) come from `esphome/devices/zillominee.yaml`, the addresses of HA and of the PC from the root's `.env` (see `.env.example`) |
| `build/dashboards/zillominee.yaml` | the dashboard produced, to paste into the raw configuration editor (or saved by `lovelace/config/save`): do not edit it by hand; out of git, since it holds the addresses of `.env` |

What is **not** here, being shared by all the displays and provided by the core:

- the `custom:zilloscope-card` card (the core's `web/card/`, built into `build/`), set for the Zillominee by its
  parameters (`device:`, LED style `ws2812`); it loads the Zillominee's mirror module (`/local/zilloscope/zillominee.js`);
- the "Zilloscope Cast" add-on (the core's `addon/`), where the Zillominee is an entry of the list of displays
  (E1.31 relay, DLNA player `media_player.zillominee`).

Nothing is kept from the original firmware (decision of 2026-11-27): the device comes back into Home Assistant as a
new device, with the simulator's entity names under the name `Zillominee` (`sensor.zillominee_mode`, …, like
`sensor.zillominee_simulator_mode`); its ESPHome name stays `zillominee` (services `esphome.zillominee_*`) and its
modes `time`, `meteo`, `effects`.

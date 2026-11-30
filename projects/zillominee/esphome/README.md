# ESPHome: the Zillominee

Everything ESPHome compiles for the Zillominee (35 × 25, WS2815 at 12 V, ESP32 without PSRAM). The core (`components/` at the
root of the repository) brings the controller, the modes `clock`, `weather` and `effects`, the fonts and the effects'
drawing kit; this folder brings what is specific to this display, **all** its screens included (the core has none).

| Folder | Content |
|---|---|
| `devices/` | `zillominee.yaml`: configuration shared by the device and the simulator (core, modes `time`, `meteo` and `effects`, screens, effects, names seen by Home Assistant); `zillominee-esp32.yaml`: the hardware (board, serpentine WS2815 strip, rotation, power relay, light), which includes the first one |
| `components/zillominee_screens/` | the screens drawn for 35 × 25, all required, without pictures: splash (`splash`), waiting for the connection (`waiting`), notification, OTA and stream (`ota_stream`), offline, views of the time (`clock_view`) and of the weather (`weather_icons`); registration in `screens.cpp` |
| `components/zillominee_effects/` | the 10 effect types, for 35 × 25: `fire` (the original fire), `aquarium`, `sapin`, `snow`, `aliens`, `aurora`, `matrix`, `plasma`, `warp`, `sunset`, declined into 21 effects in `zillominee.yaml`; shared helpers in `kit.h`; no effect comes from the core |

Rules:

- **Flat** components (ESPHome only compiles the files at the root of a component), added to the core's registries by
  their `__init__.py`.
- **No lambdas** in the YAML: the simulator and the Home Assistant card could not run them.
- The YAML files read the core and the project's components as `type: local`:

  ```yaml
  external_components:
    - source: { type: local, path: ../../../../components }  # the core, at the root of the repository
    - source: { type: local, path: ../components }           # the Zillominee's components
  ```

- Never compile nor flash without an explicit request. The Zillominee's original component is also called
  `zilloscope`: one YAML never loads both.

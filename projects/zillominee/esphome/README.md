# ESPHome: the Zillominee

Everything ESPHome compiles for the Zillominee (35 × 25, WS2815 at 12 V, ESP32 without PSRAM). The core (`components/` at the
root of the repository) brings the controller, the modes `clock`, `weather` and `effects`, the fonts and the effects'
drawing kit; this folder brings what is specific to this display, **all** its screens included (the core has none).

| Folder | Content |
|---|---|
| `devices/` | `zillominee.yaml`: configuration shared by the device and the simulator (core, modes `time`, `meteo`, `effects` and `paint`, screens, effects, the paint extension, names seen by Home Assistant); `zillominee-esp32.yaml`: the hardware (board, serpentine WS2815 strip, rotation, power relay, light), which includes the first one |
| `components/zillominee_screens/` | the screens drawn for 35 × 25, all required, without pictures: splash (`splash`), waiting for the connection (`waiting`), notification, OTA and stream (`ota_stream`), offline, views of the time (`clock_view`) and of the weather (`weather_icons`); registration in `screens.cpp` |
| `components/zillominee_effects/zillominee_effect_<type>/` | an effect type for 35 × 25, in a component of its own: its code, its options and its icon (`__init__.py`), its tests (`tests/`). `fire` is the original fire; several have more than one line in `zillominee.yaml`, one per style. Their maths and their drawing tools are the core's (`zilloscope_fx`, `frame.h` above all); no effect comes from the core |

Tests (`tools/run_tests.py`): those of each effect in its component (`fire` and the `origin` style of `matrix` against
the original's, each effect drawn alone as in its run, up to 35 days at its fastest); the pixel witness in
`../tests/witness/` (`scenario.txt` on `zillominee.yaml`: boot, clock through midnight, weather, the effects, paint,
notifications, stream, OTA, offline; `styles.txt` on `styles-icon/` and `styles-big/`, the screens' other styles), to
record again after a deliberate change of a drawing (`tools/run_tests.py --record-witness`); and a mirror joining
each effect after 4,000 steps (`tests/join_test.cpp`), which must draw the device's pixels.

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

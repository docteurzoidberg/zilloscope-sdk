# Effects on the ESP32: budget, measurement, what makes them fast

An effect renders once per 33 ms step, on the device and in its mirrors. On the device the step also carries the
rest of the loop (the LED output, the network), and an effect that takes too long makes the controller catch up
missed steps in the next loop: the image stutters. The mirrors do not notice (same pixels, late), the room does.

The numbers below were measured on the Zillominee (ESP32 at 240 MHz, 35 x 25 WS2815) on 2026-12-03, and Megazillo's
computation alone on its own board (ESP32-S3 at 240 MHz, 192 x 64) on 2026-12-06.

## The budget

On the Zillominee, in its real loop, an effect's render of **8 ms** never missed a step; **14 ms** missed 3 % of them,
**16 ms** about 20 %, **24 ms** all of them (about 13 frames per second instead of 30). Aim under **8 ms** there. The
ESP32-S3 of Megazillo is faster but drives 12 288 pixels, and its budget in the real loop (the HUB75 output, the
network) is not measured yet; its effects' computation alone, on the bench (stage 2):

| Effect | avg | max |  | Effect | avg | max |
|---|---|---|---|---|---|---|
| plasma | 5.2 ms | 5.3 ms |  | snow | 1.8 ms | 2.0 ms |
| fire (block 1) | 5.1 ms | 146 ms |  | fire | 1.3 ms | 20 ms |
| aurora | 4.4 ms | 4.4 ms |  | matrix | 0.7 ms | 0.8 ms |
| bubbles | 4.0 ms | 4.1 ms |  | trees | 0.6 ms | 0.6 ms |
| warp | 2.6 ms | 3.4 ms |  | fire (block 4) | 0.5 ms | 3.5 ms |
| sunset | 2.0 ms | 2.0 ms |  | aliens | 0.5 ms | 0.8 ms |

The fire's max is its first frame: a stepped simulation that replays its last seconds when it starts.

## Measure, cheapest first

1. **On the PC** (seconds, no hardware):

   ```bash
   tools/bench_effects.py zillominee [effect ...]
   ```

   Builds the working tree's effects and the last commit's side by side and renders each effect alone (an effect
   named but not in the YAML: the project's type of that name, with its default options) (1000 steps
   from 0 ms, a day and 23 days): whether its frames changed (a hash of every frame; exit 1 when they did) and the
   render time before and after. The PC is 50 to 200 times faster than the ESP32 (more so on float code): use it to
   compare two versions, not for the budget.

2. **On a test board of the display's chip** (a bare ESP32 DevKit for the Zillominee; for Megazillo an ESP32-S3,
   its own board before it is in service), by USB:

   ```bash
   tools/bench_effects.py zillominee [effect ...] --port /dev/ttyUSB0
   ```

   A plain ESP-IDF firmware (`tools/effect_bench/board/`): no ESPHome, no LEDs, no network, the effects' code built
   with the ESP-IDF ESPHome installs and the display's settings (`-Os`, 240 MHz, no fused multiply-add; the chip's
   own in `sdkconfig.defaults.<chip>`: flash in DIO at 40 MHz on the ESP32, octal flash and PSRAM at 80 MHz on the
   ESP32-S3). The chip is the one of the project's hardware YAML (`--chip esp32s3` to force it). It prints the render time of the computation alone, and whether the chip draws the same frames as
   the PC (it did, for all 21 effects of the Zillominee). About 15 % under the times in the device's loop. It flashes
   the board: a test board, never a display in use. On WSL, attach it first (`usbipd attach --wsl --busid <id>`); the
   ESP32-S3's console is the chip's own USB (`/dev/ttyACM0`), which disappears at each reset: attach it with
   `--auto-attach`. Compile an ESP32 display once before, for ESPHome to install its ESP-IDF.

3. **On the display**, last, with the user's agreement (it means flashing it): a measurement build with
   `effect_timing: true` in the `zilloscope:` block logs every 10 s the running effect's render times and the loop
   ticks that caught up steps; then

   ```bash
   tools/measure_effects.py projects/zillominee/esphome/devices/zillominee-esp32.yaml [effect ...] --seconds 35
   ```

   switches the display to each effect through ESPHome's API, reads those lines and puts the mode back. The option
   is the device's alone (the fingerprint does not change). Flash the regular firmware afterwards (built from the
   last commit: a `git worktree` of HEAD when the working tree has changes).

## What costs, on the ESP32

- **Floats.** The FPU is single precision; a `double` is computed in software (never in an effect). Float division,
  `std::sqrt`, float/int conversions cost several to tens of cycles. Integer and table code is cheap: the
  Zillominee's fire, all integers, takes 2.8 ms; Megazillo's plasma on an 8-bit sine table, 0.4 ms on 875 LEDs.
- **`-Os`.** ESPHome builds for size: the small helpers of the inner loops (`fx::floor`, `wave`, `std::min`) stay
  function calls. `zilloscope_fx/hot.h`, included first by an effect's source file, compiles it with `-O2` (GCC
  only; same pixels: `-ffp-contract=off` still holds). Aurora 11.9 -> 7.6 ms, sapin 1.8 -> 0.65 ms; flash +37 KB
  for the Zillominee's 21 effects.
- **`uint32_t` is `unsigned long`** on the ESP32 and the ESP32-S3 (ESP-IDF 5), `unsigned int` on the PC and in
  WebAssembly: `std::min(t, 7000u)` builds natively and fails for the device. `fx::min` / `fx::max` take two integers
  of different types (the bench firmware catches the others: it builds the effects for the chip).
- **Library calls.** `std::floor` is a call into newlib: `fx::floor` gives the same float for every input, without
  it (`wave` and `round_js` use it).
- **Supersampling.** 3 x 3 samples per LED are 7 875 samples per frame on 35 x 25: everything inside is paid 9 times.

## What worked, at identical pixels

Measured on the test board, before -> after (the Zillominee, `-Os` then `hot.h`):

| Effect | Before | After | How |
|---|---|---|---|
| sunset (4 variants) | 23 to 27 ms | 4.3 to 5.5 ms | per sample row: palettes, the sun's stripes, the grid's depth, the sea's reflection; `sqrt` skipped when the squared distance already decides |
| plasma neon | 16 ms | 4.8 ms | tables of the waves of x, of y and of x + y (three of the field's four terms) |
| aurora | 16 ms | 7.6 ms | the sky per sample row; `hot.h` |
| aquarium, plasma rainbow | 8.6, 4.7 ms | 3.4, 2.0 ms | `fx::floor`; `hot.h` |

The rule that keeps the pixels: compute once what depends only on a row, a column or the frame, **with the very same
float expression, its operands in the same order**. A table of `wave(x * k + p)` per column gives the same floats as
computing it per pixel; `a + b + c` summed in another order does not.

Check: `tools/bench_effects.py <project>` says `same` for every effect, the pixel witnesses of `tools/run_tests.py`
stay identical, and `tools/simulator.py <project> test mirror` shows no difference.

## Approximations: tried, not kept

They change pixels (the witnesses are then recorded again, `tools/run_tests.py --record-witness`, with the user's
agreement). Worth it only for a large gain:

- the fast inverse square root (one Newton step) instead of `std::sqrt`: invisible on the plasmas (1 to 2 levels,
  at most 15), visible on the sun's edge of sunset (up to 74 levels);
- aurora's inner loop in fixed point (heights x 256, colours x 4096): a third of the LEDs one level off (14 at
  most), 7.6 -> 6.1 ms only: the per-column waves, the sky and the frame's rounding stay in floats. A large gain
  would mean writing the effect in integers throughout, as the fire is.

## Writing a new effect

The `new-effect` skill (`.claude/skills/new-effect/`) goes through it: mock-ups, the kits, the rules, these stages.

#!/usr/bin/env python3
"""The effect bench: each effect of a display's YAML rendered alone, outside a display's loop (see zstool.effect_bench
and components/zilloscope_fx/PERFORMANCE.md).

    tools/bench_effects.py <project> [effect ...] [--steps N]
        on the PC: the working tree's effects against the last commit's; same frames (hash of every frame) and the
        render times before -> after. Exit 1 when an effect's frames changed. Default 1000 steps from each of three
        start times (0, a day, 23 days).
    tools/bench_effects.py <project> [effect ...] --port /dev/ttyUSB0 [--chip esp32|esp32s3] [--steps N]
        on a bare board of the display's chip by USB (an ESP32 for the Zillominee, an ESP32-S3 for Megazillo: the
        chip of the project's hardware YAML, or --chip), a plain ESP-IDF firmware with the display's compile
        settings, no ESPHome, no LEDs, no network: the render times of the computation alone, and whether the chip
        draws the same frames as the PC. Default 300 steps from each start time. Flashes the board: a test board, or
        a display's own board before it is in service, never a display in use.

Linux (WSL: the board attached with usbipd; a board on the chip's own USB, as the ESP32-S3's /dev/ttyACM0, with
--auto-attach: it disappears at each reset). The board's firmware is built with the ESP-IDF ESPHome installs: compile
an ESP32 display once before (tools/toolchain.py run esphome compile <yaml>)."""
import sys

import zstool
from zstool import effect_bench
from zstool.locate import require_esphome_python

USAGE = __doc__.split("\n\n")[1]


def table(rows, headers) -> None:
    widths = [max(len(str(row[i])) for row in [headers, *rows]) for i in range(len(headers))]
    for row in [headers, *rows]:
        print("  ".join(str(cell).ljust(width) if i == 0 else str(cell).rjust(width)
                        for i, (cell, width) in enumerate(zip(row, widths))))


def ms(avg_us: float) -> str:
    return f"{avg_us / 1000:.2f}"


def main(argv) -> None:
    zstool.start(argv)
    args = argv[1:]
    if not args or args[0] in ("-h", "--help"):
        raise SystemExit(USAGE)
    port, chip, steps, names = None, None, None, []
    it = iter(args[1:])
    for arg in it:
        if arg == "--port":
            port = next(it, None)
        elif arg == "--chip":
            chip = next(it, None)
            if chip not in effect_bench.CHIPS:
                raise SystemExit(f"--chip: one of {', '.join(effect_bench.CHIPS)}")
        elif arg == "--steps":
            steps = int(next(it, "0"))
        elif arg.startswith("-"):
            raise SystemExit(USAGE)
        else:
            names.append(arg)
    project = args[0]
    shared = effect_bench.project_yaml(project)
    width, height, effects = effect_bench.effects_of(shared, names)
    folder = effect_bench.OUT / project
    folder.mkdir(parents=True, exist_ok=True)

    if port is None:
        steps = steps or 1000
        effect_bench.stage(effect_bench.ROOT, project, folder / "now" / "src", width, height, effects, steps)
        head = effect_bench.head_tree(project, folder / "head-tree")
        effect_bench.stage(head, project, folder / "head" / "src", width, height, effects, steps)
        after = effect_bench.native(folder / "now" / "src", steps)
        before = effect_bench.native(folder / "head" / "src", steps)
        rows, changed = [], []
        for name, _, _ in effects:
            b, a = before.get(name), after.get(name)
            if a is None or a[0] is None:
                rows.append((name, "unknown type", "", "", ""))
                continue
            if b is None or b[0] is None:
                same = "new"
            else:
                same = "same" if a[0] == b[0] else "CHANGED"
                if a[0] != b[0]:
                    changed.append(name)
            rows.append((name, same, f"{b[2]:.1f}" if b and b[0] else "", f"{a[2]:.1f}", str(a[3])))
        print(f"{project}: {width} x {height}, {steps} steps x 3 start times, on this PC (us per render; the ESP32 "
              f"is 50 to 200 times slower, more so on float code)")
        table(rows, ("effect", "frames vs HEAD", "before", "after", "max"))
        if changed:
            raise SystemExit(f"frames changed: {', '.join(changed)} (an optimisation keeps them; a deliberate change "
                             f"records the witnesses again: tools/run_tests.py --record-witness)")
        return

    steps = steps or 300
    chip = chip or effect_bench.chip_of(project)
    python = require_esphome_python("it brings the ESP-IDF")
    board = folder / chip
    board.mkdir(exist_ok=True)
    effect_bench.stage(effect_bench.ROOT, project, board / "src", width, height, effects, steps)
    log = folder / f"{chip}.log"
    print(f"building and flashing the bench firmware for the {chip} on {port} (log: {log.relative_to(effect_bench.ROOT)})",
          flush=True)
    effect_bench.flash(board, chip, port, str(python), log)
    # The PC's frames of the same tree, for the comparison
    effect_bench.stage(effect_bench.ROOT, project, folder / "now" / "src", width, height, effects, steps)
    pc = effect_bench.native(folder / "now" / "src", steps)
    print(f"flashed; the board renders {len(effects)} effect(s), {steps} steps x 3 start times each...", flush=True)
    # A generous bound: 50 ms per render for the Zillominee's 875 LEDs, as much per 875 pixels on a larger display
    per_render = 0.05 * max(1.0, width * height / 875)
    output = effect_bench.read_board(port, 60 + len(effects) * steps * 3 * per_render,
                                     lambda line: print(f"  {line.removeprefix('BENCH ')}", flush=True))
    board_results = effect_bench.parse(output)
    rows = []
    for name, _, _ in effects:
        r = board_results.get(name)
        if r is None or r[0] is None:
            rows.append((name, "", "", "unknown type"))
            continue
        same = pc.get(name, (None,))[0] == r[0]
        rows.append((name, ms(r[2]), f"{r[3] / 1000:.2f}", "same" if same else "DIFFERENT"))
    print(f"{project}: {width} x {height}, on the board's {chip}, the computation alone (ms per render)")
    table(rows, ("effect", "avg", "max", "frames vs PC"))


if __name__ == "__main__":
    main(sys.argv)

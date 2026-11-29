#!/usr/bin/env python3
"""Builds to WebAssembly in build/wasm/, for every display or the ones named (tools/build_wasm.py zillominee [sim|web]):
its configuration first (tools/gen_config.py --check, validated by ESPHome, in build/generated/<project>/), then its
simulated device (<project>_sim.mjs, for the Node server) and its mirror (<project>_web.mjs, for the page and the
card). Displays: projects/<project>/esphome/devices/<project>.yaml, and the core's tests/esphome/devices/testbed.yaml.

    tools/build_wasm.py [project...] [sim|web]

ESPHome's Python: ESPHOME_PYTHON (environment or .env), see zstool.locate. Emscripten: emcc on PATH, else emsdk
(EMSDK_DIR, or ~/sdk/emsdk)."""
import shutil
import sys

from zstool import ROOT, toolchain
from zstool.displays import displays
from zstool.locate import emsdk_environment, esphome_python
from zstool.run import run

PARTS = ("sim", "web")


def parse(argv, known) -> tuple:
    """(projects, parts) from the arguments: display names, and "sim" or "web" to build only the device or only the
    mirror (the last one given wins). No name: every display."""
    parts = PARTS
    wanted = []
    for argument in argv:
        if argument in PARTS:
            parts = (argument,)
        else:
            wanted.append(argument)
    for project in wanted:
        if project not in known:
            raise SystemExit(f"unknown display: {project} (known: {' '.join(known)})")
    return wanted or list(known), parts


def main(argv) -> None:
    toolchain.maybe_reexec(sys.argv)
    known = displays()
    wanted, parts = parse(argv, known)
    python = esphome_python()
    if python is None:
        raise SystemExit("no Python with ESPHome: pip install -r tools/requirements.txt in a venv, "
                         "then set ESPHOME_PYTHON in .env (see .env.example)")

    targets = ["zs_logic"]
    for project in wanted:
        run([python, ROOT / "tools" / "gen_config.py", "--check", known[project]])
        targets += [f"{project}_{part}" for part in parts]

    environment = emsdk_environment()
    emcmake = shutil.which("emcmake", path=environment.get("PATH")) or "emcmake"
    generator = ["-G", "Ninja"] if shutil.which("ninja", path=environment.get("PATH")) else []
    run([emcmake, "cmake", "-S", ROOT, "-B", ROOT / "build" / "wasm", *generator, "-DCMAKE_BUILD_TYPE=Release"],
        quiet=True, env=environment)
    run(["cmake", "--build", ROOT / "build" / "wasm", "--target", *targets], env=environment)


if __name__ == "__main__":
    main(sys.argv[1:])

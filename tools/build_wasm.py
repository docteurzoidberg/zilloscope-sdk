#!/usr/bin/env python3
"""Builds to WebAssembly in build/wasm/, for every display or the ones named (tools/build_wasm.py zillominee [sim|web]):
its configuration first (tools/gen_config.py --check, validated by ESPHome, in build/generated/<project>/), then its
simulated device (<project>_sim.mjs, for the Node server) and its mirror (<project>_web.mjs, for the page and the
card). Displays: projects/<project>/esphome/devices/<project>.yaml, and the core's tests/esphome/devices/testbed.yaml.

    tools/build_wasm.py [project...] [sim|web]

ESPHome's Python: the tools' venv, ZS_PYTHON (environment or .env), see zstool.locate. Emscripten: emcc on PATH, else emsdk
(EMSDK_DIR, or ~/sdk/emsdk). The build date is the last commit's (SOURCE_DATE_EPOCH, unless given)."""
import os
import shutil
import subprocess
import sys

import zstool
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


def commit_date() -> str | None:
    """The date of the last commit, in seconds: the build date the simulator declares to Home Assistant
    (sim/port/sim.cpp: __DATE__ and __TIME__, which Clang takes from SOURCE_DATE_EPOCH). The same sources give the
    same .wasm, byte for byte, on every machine and in the image."""
    try:
        result = subprocess.run(["git", "-C", str(ROOT), "log", "-1", "--format=%ct"], capture_output=True, text=True)
    except OSError:
        return None
    if result.returncode != 0 or not result.stdout.strip():
        return None
    return result.stdout.strip()


def main(argv) -> None:
    # Before zstool.start: run again in the image, the script takes it along (a worktree's .git is not there).
    if not os.environ.get("SOURCE_DATE_EPOCH") and (date := commit_date()):
        os.environ["SOURCE_DATE_EPOCH"] = date
    zstool.start(sys.argv)
    known = displays()
    wanted, parts = parse(argv, known)
    python = esphome_python()
    if python is None:
        raise SystemExit("no Python with ESPHome: pip install -r tools/requirements.txt in a venv, "
                         "then set ZS_PYTHON in .env (see .env.example)")

    targets = ["zs_logic"]
    for project in wanted:
        run([python, ROOT / "tools" / "gen_config.py", "--check", known[project]])
        targets += [f"{project}_{part}" for part in parts]

    environment = emsdk_environment()
    emcmake = shutil.which("emcmake", path=environment.get("PATH")) or "emcmake"
    generator = ["-G", "Ninja"] if shutil.which("ninja", path=environment.get("PATH")) else []
    build = toolchain.build_dir(ROOT / "build" / "wasm")
    run([emcmake, "cmake", "-S", ROOT, "-B", build, *generator, "-DCMAKE_BUILD_TYPE=Release"],
        quiet=True, env=environment)
    run(["cmake", "--build", build, "--target", *targets], env=environment)


if __name__ == "__main__":
    main(sys.argv[1:])

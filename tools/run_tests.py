#!/usr/bin/env python3
"""Runs the unit tests of the tools (tests/tools/) and of the core's type registry (tests/registry/, with ESPHome's
Python), then builds and runs the native tests of the shared code in
build/native/: E1.31 packets (tests/e131-packets/packets.txt, written and read byte for byte by the cast, the
simulator, the relay and the display), placement and the arbitration scenarios shared with the relay
(tests/e131-arbitration/);
the controller and its stream mode with the test project (tests/test_project.h), at 35 x 25 and 192 x 64; the
Zillominee's effects (fire against its original, aquarium stateless); the web channel's protocol and its features,
with the messages they share with the page and the relay (tests/web-channel/vectors.txt); the paint
operations (tests/paint/vectors.txt); the drawing kit (text decoding, alignment and clipping, colours, sine,
generator, gradient); the pixel witnesses and the late mirror of each project (--record-witness rewrites the
witnesses after a deliberate change). Then the add-on's Rust tests (cargo test in addon/: the relay, its web channel
client against the same shared messages, the same arbitration scenarios; the cast), and in web/ the TypeScript tests
(npm test: the page's paint operations and its web channel messages against the same vectors) and the type check (npm run check: the card, the page, the simulator).

A suite that cannot run here (no cargo, no web/node_modules) is skipped and listed at the end; with --strict, or the
CI variable set, a skipped suite fails the run.

    tools/run_tests.py [--record-witness] [--strict]"""
import os
import shutil
import subprocess
import sys

import zstool
from zstool import ROOT, toolchain
from zstool.locate import WINDOWS, esphome_python
from zstool.run import run

USAGE = "usage: run_tests.py [--record-witness] [--strict]"

# The suites that could not run, with why: listed at the end of the run
skipped: list[str] = []


def skip(suite: str, why: str) -> None:
    skipped.append(suite)
    print(f"{suite}: skipped ({why})", flush=True)


def finish(strict: bool) -> None:
    """The run's last line: the skipped suites, which fail it when strict."""
    if not skipped:
        print("all suites ran", flush=True)
        return
    line = f"skipped: {', '.join(skipped)}"
    if strict:
        raise SystemExit(line + " (--strict or CI: a suite that did not run fails the run)")
    print(line, flush=True)


def tools_tests() -> None:
    """tests/tools/, with the standard library only: one line when they pass, their whole output when they fail."""
    result = subprocess.run([sys.executable, "-m", "unittest", "discover", "-q", "-s", ROOT / "tests" / "tools"],
                            capture_output=True, text=True, encoding="utf-8", errors="replace")
    if result.returncode != 0:
        print(result.stdout + result.stderr, file=sys.stderr)
        raise SystemExit("tools: tests fail")
    ran = next((line for line in result.stderr.splitlines() if line.startswith("Ran ")), "")
    print(f"tools: {ran.removeprefix('Ran ').split(' in ')[0]}, 0 failure(s)", flush=True)


# The pixel witnesses (tests/witness_test.cpp): name, configuration (a YAML of the project), scenario, witness.
WITNESSES = [
    ("megazillo", "projects/megazillo/esphome/devices/megazillo.yaml",
     "projects/megazillo/tests/witness/scenario.txt", "projects/megazillo/tests/witness/megazillo-port.witness"),
    ("zillominee", "projects/zillominee/esphome/devices/zillominee.yaml",
     "projects/zillominee/tests/witness/scenario.txt", "projects/zillominee/tests/witness/zillominee.witness"),
    *((f"zillominee_{style}", f"projects/zillominee/tests/witness/styles-{style}/zillominee.yaml",
       "projects/zillominee/tests/witness/styles.txt", f"projects/zillominee/tests/witness/styles-{style}/zillominee.witness")
      for style in ("icon", "big")),
]
# A mirror joining each effect late (tests/join_test.cpp), per witness configuration with effects: the effects known
# to diverge, a fault to be fixed (an effect whose state outlives the controller's replay); none for now.
JOINS = [
    ("megazillo", []),
    ("zillominee", []),
]


def registry_tests(python) -> None:
    """tests/registry/, the core's type registry (registry.py), with ESPHome's Python: one line when they pass."""
    result = subprocess.run([python, "-m", "unittest", "discover", "-q", "-s", ROOT / "tests" / "registry"],
                            capture_output=True, text=True, encoding="utf-8", errors="replace")
    if result.returncode != 0:
        print(result.stdout + result.stderr, file=sys.stderr)
        raise SystemExit("registry: tests fail")
    ran = next((line for line in result.stderr.splitlines() if line.startswith("Ran ")), "")
    print(f"registry: {ran.removeprefix('Ran ').split(' in ')[0]}, 0 failure(s)", flush=True)


def quiet(suite: str, args, cwd) -> subprocess.CompletedProcess:
    """Runs a suite's command: its whole output when it fails."""
    result = subprocess.run(args, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if result.returncode != 0:
        print(result.stdout + result.stderr, file=sys.stderr)
        raise SystemExit(f"{suite}: tests fail")
    return result


def rust_tests() -> None:
    """cargo test in addon/ (the relay, the cast, what they share): one line when they pass; skipped without cargo."""
    if shutil.which("cargo") is None:
        skip("rust", "no cargo: the Rust of addon/rust-toolchain.toml, or the toolchain's image")
        return
    result = quiet("rust", ["cargo", "test", "--locked"], ROOT / "addon")
    counts = [line.split()[3] for line in result.stdout.splitlines() if line.startswith("test result: ok.")]
    print(f"rust: {sum(int(count) for count in counts)} tests, 0 failure(s)", flush=True)


def web_tests() -> None:
    """npm test then npm run check in web/: one line when they pass; skipped without node_modules."""
    if not (ROOT / "web" / "node_modules").is_dir():
        skip("web", "no web/node_modules: npm ci in web/")
        return
    npm = toolchain.tool("npm")
    result = quiet("web", [npm, "test"], ROOT / "web")
    passed = next((line for line in result.stdout.splitlines() if line.startswith("# pass ")), "# pass ?")
    print(f"web: {passed.removeprefix('# pass ')} tests, 0 failure(s)", flush=True)
    quiet("web types", [npm, "run", "check"], ROOT / "web")
    print("web types: tsc, 0 error(s)", flush=True)


def main(argv) -> None:
    zstool.start(sys.argv)
    if any(arg not in ("--record-witness", "--strict") for arg in argv):
        raise SystemExit(USAGE)
    strict = "--strict" in argv or bool(os.environ.get("CI"))
    toolchain.prepare()  # in the toolchain's image: web/node_modules as package-lock.json says
    tools_tests()
    python = esphome_python()
    if python is None:
        raise SystemExit("no Python with ESPHome: pip install -r tools/requirements.txt in a venv, "
                         "then set ZS_PYTHON in .env (see .env.example)")
    registry_tests(python)
    build = toolchain.build_dir(ROOT / "build" / "native")

    # The configurations the witnesses replay on (build/witness/<name>/<project>/, apart from the simulators').
    for name, yaml, _, _ in WITNESSES:
        run([python, ROOT / "tools" / "gen_config.py", "--out", build.parent / "witness" / name, ROOT / yaml], quiet=True)
    generator = ["-G", "Ninja"] if shutil.which("ninja") else []
    run(["cmake", "-S", ROOT, "-B", build, *generator, "-DCMAKE_BUILD_TYPE=Debug"], quiet=True)
    run(["cmake", "--build", build])

    def test(name, *args):
        run([build / (name + (".exe" if WINDOWS else "")), *args])

    test("zs_e131_test", ROOT / "tests" / "e131-arbitration", ROOT / "tests" / "e131-packets" / "packets.txt")
    test("zs_controller_test")
    test("zs_stream_mode_test")
    test("zs_zillominee_effects_test")
    vectors = ROOT / "tests" / "web-channel" / "vectors.txt"  # the web channel's shared messages
    test("zs_web_protocol_test", vectors)
    test("zs_home_feature_test", vectors)
    test("zs_storage_feature_test", vectors)
    test("zs_paint_test", ROOT / "tests" / "paint" / "vectors.txt")
    test("zs_paint_mode_test", vectors)
    test("zs_gfx_test")
    for name, diverging in JOINS:
        test(f"zs_{name}_join_test", *(["--diverging", ",".join(diverging)] if diverging else []))
    for name, _, scenario, witness in WITNESSES:
        test(f"zs_{name}_witness_test", ROOT / scenario, ROOT / witness,
             *(["--record"] if "--record-witness" in argv else []))
    rust_tests()
    web_tests()
    finish(strict)


if __name__ == "__main__":
    main(sys.argv[1:])

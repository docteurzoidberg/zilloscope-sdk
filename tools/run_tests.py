#!/usr/bin/env python3
"""Runs the unit tests of the tools (tests/tools/) and of the core's type registry (tests/registry/, with ESPHome's
Python), then builds and runs the native tests of the shared code in
build/native/: E1.31 packets, placement and the arbitration scenarios shared with the relay (tests/e131-arbitration/);
the controller and its stream mode with the test project (tests/test_project.h), at 35 x 25 and 192 x 64; the
Zillominee's effects (fire against its original, aquarium stateless); the web channel's protocol; the paint
operations (tests/paint/vectors.txt); the drawing kit (text decoding, alignment and clipping, colours, sine,
generator, gradient); Megazillo's witness (projects/megazillo/tests/witness/; --record-witness rewrites it after a
deliberate change). Then the TypeScript tests of web/ (npm test), when web/node_modules is installed: the page's
paint operations against the same vectors.

    tools/run_tests.py [--record-witness]"""
import shutil
import subprocess
import sys

import zstool
from zstool import ROOT, toolchain
from zstool.locate import WINDOWS, esphome_python
from zstool.run import run

USAGE = "usage: run_tests.py [--record-witness]"


def tools_tests() -> None:
    """tests/tools/, with the standard library only: one line when they pass, their whole output when they fail."""
    result = subprocess.run([sys.executable, "-m", "unittest", "discover", "-q", "-s", ROOT / "tests" / "tools"],
                            capture_output=True, text=True, encoding="utf-8", errors="replace")
    if result.returncode != 0:
        print(result.stdout + result.stderr, file=sys.stderr)
        raise SystemExit("tools: tests fail")
    ran = next((line for line in result.stderr.splitlines() if line.startswith("Ran ")), "")
    print(f"tools: {ran.removeprefix('Ran ').split(' in ')[0]}, 0 failure(s)", flush=True)


def registry_tests(python) -> None:
    """tests/registry/, the core's type registry (registry.py), with ESPHome's Python: one line when they pass."""
    result = subprocess.run([python, "-m", "unittest", "discover", "-q", "-s", ROOT / "tests" / "registry"],
                            capture_output=True, text=True, encoding="utf-8", errors="replace")
    if result.returncode != 0:
        print(result.stdout + result.stderr, file=sys.stderr)
        raise SystemExit("registry: tests fail")
    ran = next((line for line in result.stderr.splitlines() if line.startswith("Ran ")), "")
    print(f"registry: {ran.removeprefix('Ran ').split(' in ')[0]}, 0 failure(s)", flush=True)


def web_tests() -> None:
    """npm test in web/: one line when they pass, their whole output when they fail; skipped without node_modules."""
    if not (ROOT / "web" / "node_modules").is_dir():
        print("web: skipped (no web/node_modules: npm ci in web/)", flush=True)
        return
    result = subprocess.run([toolchain.tool("npm"), "test"], cwd=ROOT / "web", capture_output=True, text=True,
                            encoding="utf-8", errors="replace")
    if result.returncode != 0:
        print(result.stdout + result.stderr, file=sys.stderr)
        raise SystemExit("web: tests fail")
    passed = next((line for line in result.stdout.splitlines() if line.startswith("# pass ")), "# pass ?")
    print(f"web: {passed.removeprefix('# pass ')} tests, 0 failure(s)", flush=True)


def main(argv) -> None:
    zstool.start(sys.argv)
    if argv not in ([], ["--record-witness"]):
        raise SystemExit(USAGE)
    tools_tests()
    python = esphome_python()
    if python is None:
        raise SystemExit("no Python with ESPHome: pip install -r tools/requirements.txt in a venv, "
                         "then set ZS_PYTHON in .env (see .env.example)")
    registry_tests(python)
    build = toolchain.build_dir(ROOT / "build" / "native")

    # The configuration the witness replays on (build/generated/megazillo/).
    run([python, ROOT / "tools" / "gen_config.py", ROOT / "projects/megazillo/esphome/devices/megazillo.yaml"],
        quiet=True)
    generator = ["-G", "Ninja"] if shutil.which("ninja") else []
    run(["cmake", "-S", ROOT, "-B", build, *generator, "-DCMAKE_BUILD_TYPE=Debug"], quiet=True)
    run(["cmake", "--build", build])

    def test(name, *args):
        run([build / (name + (".exe" if WINDOWS else "")), *args])

    test("zs_e131_test", ROOT / "tests" / "e131-arbitration")
    test("zs_controller_test")
    test("zs_stream_mode_test")
    test("zs_zillominee_effects_test")
    test("zs_web_protocol_test")
    test("zs_home_feature_test")
    test("zs_storage_feature_test")
    test("zs_paint_test", ROOT / "tests" / "paint" / "vectors.txt")
    test("zs_paint_mode_test")
    test("zs_gfx_test")
    witness = ROOT / "projects" / "megazillo" / "tests" / "witness"
    if argv == ["--record-witness"]:
        test("zs_megazillo_witness_test", witness / "scenario.txt", witness / "megazillo-port.witness", "--record")
    else:
        test("zs_megazillo_witness_test", witness / "scenario.txt", witness / "megazillo-port.witness")
    web_tests()


if __name__ == "__main__":
    main(sys.argv[1:])

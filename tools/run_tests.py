#!/usr/bin/env python3
"""Builds and runs the native tests of the shared code in build/native/: E1.31 packets, placement and the
arbitration scenarios shared with the relay (tests/e131-arbitration/); the controller and its stream mode with the
test project (tests/test_project.h), at 35 x 25 and 192 x 64; the Zillominee's effects (fire against its original,
aquarium stateless); Megazillo's witness (projects/megazillo/tests/witness/; --record-witness rewrites it after a
deliberate change).

    tools/run_tests.py [--record-witness]"""
import shutil
import sys

import zstool
from zstool import ROOT, toolchain
from zstool.locate import WINDOWS, esphome_python
from zstool.run import run

USAGE = "usage: run_tests.py [--record-witness]"


def main(argv) -> None:
    zstool.start(sys.argv)
    if argv not in ([], ["--record-witness"]):
        raise SystemExit(USAGE)
    python = esphome_python()
    if python is None:
        raise SystemExit("no Python with ESPHome: pip install -r tools/requirements.txt in a venv, "
                         "then set ZS_PYTHON in .env (see .env.example)")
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
    witness = ROOT / "projects" / "megazillo" / "tests" / "witness"
    if argv == ["--record-witness"]:
        test("zs_megazillo_witness_test", witness / "scenario.txt", witness / "megazillo-port.witness", "--record")
    else:
        test("zs_megazillo_witness_test", witness / "scenario.txt", witness / "megazillo-port.witness",
             "--original", witness / "megazillo.witness")


if __name__ == "__main__":
    main(sys.argv[1:])

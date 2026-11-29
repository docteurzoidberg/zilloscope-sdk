#!/usr/bin/env python3
"""What this machine has for the repository's tools, and what is missing, with the command to run (zstool.doctor).
It changes nothing. Runs where the tools run (on this machine, or in the Docker image with ZS_TOOLCHAIN=docker).

    tools/doctor.py [--json] [--offline]

--json: the form /setup reads. --offline: does not try to reach Home Assistant."""
import argparse
import json
import sys

from zstool import toolchain
from zstool.doctor import human, report


def main() -> None:
    toolchain.maybe_reexec(sys.argv)
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--json", action="store_true", help="machine-readable output, for /setup")
    parser.add_argument("--offline", action="store_true", help="do not try to reach Home Assistant")
    args = parser.parse_args()
    data = report(offline=args.offline)
    print(json.dumps(data, indent=2) if args.json else human(data))


if __name__ == "__main__":
    main()

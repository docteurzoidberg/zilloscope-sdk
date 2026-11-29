#!/usr/bin/env python3
"""Builds the Zilloscope Cast add-on's programs, the E1.31 relay and the cast service (the Cargo workspace of
addon/), as static binaries (musl, x86_64) into addon/zilloscope_cast/bin/, the files the add-on's image copies.
Tests and clippy first, unless --quick. --bump raises the patch version in config.yaml first, so that Home
Assistant offers the update (it only reinstalls an add-on whose version changed). Then tools/deploy_addon.py.

    tools/build_addon.py [--quick] [--bump]"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import zstool
from zstool import ROOT
from zstool.run import run

WORKSPACE = ROOT / "addon"
ADDON = WORKSPACE / "zilloscope_cast"
TARGET = "x86_64-unknown-linux-musl"
CRATES = ("zilloscope-relay", "zilloscope-cast")
VERSION = re.compile(r'^version: "(.*)"$', re.MULTILINE)
USAGE = "usage: build_addon.py [--quick] [--bump]"


def version(config: Path) -> str:
    match = VERSION.search(config.read_text(encoding="utf-8"))
    if not match:
        raise SystemExit(f"{config}: no version line")
    return match.group(1)


def bump(config: Path) -> tuple:
    """Raises the last number of config.yaml's version: (old, new)."""
    old = version(config)
    parts = old.split(".")
    parts[-1] = str(int(parts[-1]) + 1)
    new = ".".join(parts)
    text = config.read_text(encoding="utf-8")
    config.write_text(VERSION.sub(f'version: "{new}"', text, count=1), encoding="utf-8", newline="\n")
    return old, new


def reproducible(environ=None) -> dict:
    """The environment of the musl build, for the same binaries byte for byte on every machine and in the image:
    the version of addon/rust-toolchain.toml, paths of this copy of the repository and of CARGO_HOME rewritten
    (they end up in the panic messages), Rust's own linker instead of the system's cc and binutils."""
    environ = dict(os.environ if environ is None else environ)
    cargo_home = Path(environ.get("CARGO_HOME") or Path.home() / ".cargo")
    variable = "CARGO_TARGET_" + TARGET.upper().replace("-", "_")
    environ[variable + "_RUSTFLAGS"] = " ".join((f"--remap-path-prefix={WORKSPACE}=/zilloscope/addon",
                                                 f"--remap-path-prefix={cargo_home}=/cargo"))
    environ[variable + "_LINKER"] = "rust-lld"
    return environ


def main(argv) -> None:
    zstool.start(sys.argv)
    if not set(argv) <= {"--quick", "--bump"}:
        raise SystemExit(USAGE)
    cargo = shutil.which("cargo")
    if cargo is None:
        raise SystemExit("cargo not found: install Rust with rustup, then rustup target add " + TARGET)

    if "--quick" not in argv:
        for crate in CRATES:
            result = subprocess.run([cargo, "test", "--quiet", "-p", crate], cwd=WORKSPACE, capture_output=True,
                                    text=True, encoding="utf-8", errors="replace")
            output = result.stdout + result.stderr
            if result.returncode != 0:
                print("\n".join(output.splitlines()[-40:]), file=sys.stderr)
                raise SystemExit(f"{crate}: tests fail")
            summary = next((line for line in output.splitlines() if line.startswith("test result")), "")
            print(f"{crate}: {summary}")
        if subprocess.run([cargo, "clippy", "--quiet", "--all-targets", "--", "-D", "warnings"],
                          cwd=WORKSPACE).returncode != 0:
            raise SystemExit("clippy warnings")
    run([cargo, "build", "--quiet", "--release", "--locked", "--target", TARGET], cwd=WORKSPACE, env=reproducible())

    config = ADDON / "config.yaml"
    if "--bump" in argv:
        old, new = bump(config)
        print(f"version {old} -> {new}")

    binaries = ADDON / "bin"
    binaries.mkdir(exist_ok=True)
    for crate in CRATES:
        shutil.copy2(WORKSPACE / "target" / TARGET / "release" / crate, binaries / crate)
    print(f"add-on {version(config)}:")
    for binary in sorted(binaries.iterdir()):
        print(f"  {binary.name}  {binary.stat().st_size} bytes")


if __name__ == "__main__":
    main(sys.argv[1:])

#!/usr/bin/env python3
"""Builds the Zilloscope Cast add-on's programs, the E1.31 relay and the cast service (the Cargo workspace of
addon/, built in build/rust/), as static binaries (musl, x86_64), then gathers the add-on as Home Assistant reads it
in build/addon/zilloscope_cast/: the files of addon/zilloscope_cast/ and the binaries in bin/, the files the add-on's
image copies. Tests and clippy first, unless --quick. --bump raises the patch version in config.yaml first, so that Home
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
TARGET_DIR = ROOT / "build" / "rust"  # addon/.cargo/config.toml
TARGET = "x86_64-unknown-linux-musl"
CRATES = ("zilloscope-relay", "zilloscope-cast")  # the programs
TESTED = ("zilloscope-common", *CRATES)  # and what they share (addon/common)
STAGE = ROOT / "build" / "addon" / "zilloscope_cast"  # the add-on as Home Assistant reads it
SOURCES = ("config.yaml", "Dockerfile", "run.sh", "apparmor.txt", "DOCS.md", "translations/en.yaml",
           "translations/fr.yaml")
FILES = (*SOURCES, *(f"bin/{crate}" for crate in CRATES))  # what goes to Home Assistant, relative to STAGE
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


def assemble(addon: Path = ADDON, release: Path = TARGET_DIR / TARGET / "release", stage: Path = STAGE) -> None:
    """Gathers the add-on in stage/ from scratch: the files of addon/zilloscope_cast/ as they are now, and the
    binaries last built (in bin/)."""
    missing = [crate for crate in CRATES if not (release / crate).is_file()]
    if missing:
        raise SystemExit(f"no {', '.join(missing)} in {release} (run tools/build_addon.py first)")
    if stage.exists():
        shutil.rmtree(stage)
    for name in SOURCES:
        (stage / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(addon / name, stage / name)
    (stage / "bin").mkdir()
    for crate in CRATES:
        shutil.copy2(release / crate, stage / "bin" / crate)


def reproducible(environ=None) -> dict:
    """The environment of the musl build, for the same binaries byte for byte on every machine and in the image:
    the version of addon/rust-toolchain.toml, paths of this copy of the repository and of CARGO_HOME rewritten
    (they end up in the panic messages), Rust's own linker instead of the system's cc and binutils.
    The flags go in CARGO_ENCODED_RUSTFLAGS, separated by 0x1F: a path may hold a space, where Cargo cuts the other
    variables. With --target, they reach the target's code only (not the build scripts), and take precedence over a
    RUSTFLAGS of the machine."""
    environ = dict(os.environ if environ is None else environ)
    cargo_home = Path(environ.get("CARGO_HOME") or Path.home() / ".cargo")
    variable = "CARGO_TARGET_" + TARGET.upper().replace("-", "_")
    environ["CARGO_ENCODED_RUSTFLAGS"] = "\x1f".join((f"--remap-path-prefix={WORKSPACE}=/zilloscope/addon",
                                                      f"--remap-path-prefix={TARGET_DIR}=/zilloscope/build/rust",
                                                      f"--remap-path-prefix={cargo_home}=/cargo"))
    environ.pop(variable + "_RUSTFLAGS", None)
    environ[variable + "_LINKER"] = "rust-lld"
    environ["CARGO_TARGET_DIR"] = str(TARGET_DIR)  # as addon/.cargo/config.toml, but without addon/../ in it
    # The add-on's version in the programs (their log, the DLNA players' announces): config.yaml's
    environ["ZS_ADDON_VERSION"] = version(ADDON / "config.yaml")
    return environ


def main(argv) -> None:
    zstool.start(sys.argv)
    if not set(argv) <= {"--quick", "--bump"}:
        raise SystemExit(USAGE)
    cargo = shutil.which("cargo")
    if cargo is None:
        raise SystemExit("cargo not found: install Rust with rustup, then rustup target add " + TARGET)

    if "--quick" not in argv:
        for crate in TESTED:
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
    config = ADDON / "config.yaml"
    if "--bump" in argv:  # before the build: the programs carry the version
        old, new = bump(config)
        print(f"version {old} -> {new}")
    run([cargo, "build", "--quiet", "--release", "--locked", "--target", TARGET], cwd=WORKSPACE, env=reproducible())

    assemble()
    print(f"add-on {version(config)} in {STAGE.relative_to(ROOT).as_posix()}/:")
    for crate in CRATES:
        print(f"  bin/{crate}  {(STAGE / 'bin' / crate).stat().st_size} bytes")


if __name__ == "__main__":
    main(sys.argv[1:])

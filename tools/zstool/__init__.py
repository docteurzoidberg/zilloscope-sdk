"""Shared code of the repository's tools.

The launcher part (this module, env, locate, displays, run, toolchain) imports nothing but Python's standard library,
so that a tool starts on a machine that has only Python, and Docker for the toolchain. A script of tools/ imports it
directly (its directory is on sys.path); a script elsewhere first puts tools/ on sys.path:

    sys.path.insert(0, str(Path(__file__).resolve().parents[N] / "tools"))
    from zstool import ROOT, env

Every entry script starts with zstool.start(sys.argv).
"""
from pathlib import Path

# The repository's root: tools/zstool/__init__.py -> tools/zstool -> tools -> root.
ROOT = Path(__file__).resolve().parents[2]


def start(argv) -> None:
    """The first call of every entry script: runs it where it should run (in the Docker image with
    ZS_TOOLCHAIN=docker, see toolchain), then with the tools' interpreter (see interpreter). Returns when it already
    runs there; otherwise runs it again there and exits with its exit code."""
    from . import interpreter, toolchain

    toolchain.maybe_reexec(argv)
    interpreter.ensure(argv)

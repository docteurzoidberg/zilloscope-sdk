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
    runs there; otherwise runs it again there and exits with its exit code.

    Output goes out in UTF-8 and never fails on a character: Windows gives a pipe or a file its ANSI code page
    (cp1252), where a line of Vite (its check mark) would stop the tool. The Python programs it starts run in UTF-8
    mode too."""
    import os
    import sys

    from . import interpreter, toolchain

    for stream in (sys.stdout, sys.stderr):
        if stream is not None and hasattr(stream, "reconfigure") and stream.encoding.lower() not in ("utf-8", "utf8"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    os.environ.setdefault("PYTHONUTF8", "1")
    toolchain.maybe_reexec(argv)
    interpreter.ensure(argv)

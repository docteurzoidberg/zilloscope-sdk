"""Shared code of the repository's tools.

The launcher part (this module, env, locate, interpreter, displays, run, toolchain) imports nothing but Python's
standard library, so that a tool starts on a machine that has only Python, and Docker for the toolchain. A script
of tools/ imports it directly (its directory is on sys.path); a script elsewhere first puts tools/ on sys.path:

    sys.path.insert(0, str(Path(__file__).resolve().parents[N] / "tools"))
    from zstool import ROOT, env

Every entry script starts with zstool.start(sys.argv): the tools' scripts as they are, this machine's scripts with
host=True (see toolchain).

The tools need Python 3.10 or later (MIN_PYTHON): an older one stops here with a message, written so that it runs
on any Python 3, before the modules whose annotations it cannot read.
"""
import sys

MIN_PYTHON = (3, 10)
if sys.version_info < MIN_PYTHON:
    sys.exit("The repository's tools need Python {}.{} or later; this is Python {} ({}). Install a newer Python "
             "(python.org, Homebrew, the system's packages) and run the tool with it.".format(
                 MIN_PYTHON[0], MIN_PYTHON[1], sys.version.split()[0], sys.executable))

from pathlib import Path  # noqa: E402

# The repository's root: tools/zstool/__init__.py -> tools/zstool -> tools -> root.
ROOT = Path(__file__).resolve().parents[2]


def start(argv, host: bool = False) -> None:
    """The first call of every entry script: runs it where it should run, then with the tools' interpreter (see
    interpreter). Returns when it already runs there; otherwise runs it again there and exits with its exit code.
    A tool script (host False) goes to the Docker image with ZS_TOOLCHAIN=docker (see toolchain); one of this
    machine's scripts (host True: copies to Home Assistant, detached instances) always stays here.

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
    if not host:
        toolchain.maybe_reexec(argv)
    interpreter.ensure(argv)

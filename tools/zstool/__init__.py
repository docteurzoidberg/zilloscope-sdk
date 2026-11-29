"""Shared code of the repository's tools.

The launcher part (this module, env, locate, displays, run, toolchain) imports nothing but Python's standard library,
so that a tool starts on a machine that has only Python, and Docker for the toolchain. A script of tools/ imports it
directly (its directory is on sys.path); a script elsewhere first puts tools/ on sys.path:

    sys.path.insert(0, str(Path(__file__).resolve().parents[N] / "tools"))
    from zstool import ROOT, env
"""
from pathlib import Path

# The repository's root: tools/zstool/__init__.py -> tools/zstool -> tools -> root.
ROOT = Path(__file__).resolve().parents[2]

"""Where the tools run: on this machine (ZS_TOOLCHAIN=local, the default) or in the repository's Docker image
(ZS_TOOLCHAIN=docker). Every entry script calls maybe_reexec(sys.argv) first.

For now only the local toolchain exists: this module is the placeholder the Docker toolchain will replace, with the
same two functions."""
import os

from . import env

MODES = ("local", "docker")


def mode() -> str:
    value = env.get("ZS_TOOLCHAIN", "local")
    if value not in MODES:
        raise SystemExit(f"ZS_TOOLCHAIN={value}: expected one of {', '.join(MODES)}")
    return value


def maybe_reexec(argv) -> None:
    """Returns when the script runs where it should (local toolchain, or already inside the image); otherwise runs
    it again in the image and exits with its exit code."""
    if mode() == "local" or os.environ.get("ZS_IN_TOOLCHAIN"):
        return
    raise SystemExit("ZS_TOOLCHAIN=docker: the Docker toolchain is not available yet; set ZS_TOOLCHAIN=local")


def doctor() -> dict:
    """The toolchain section of tools/doctor.py --json."""
    return {"mode": mode(), "docker": None}

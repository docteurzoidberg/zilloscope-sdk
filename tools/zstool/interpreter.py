"""The Python interpreter the tools run with: the venv of tools/requirements.txt (zstool.locate.esphome_python). A
tool started by another Python (the relays and the npm scripts start python3) runs itself again with it, so that
the packages of the venv (ESPHome, smbprotocol, psutil) are there. Without such a venv, it goes on with the Python
that started it: the launcher needs only the standard library."""
import os
import subprocess
import sys
from pathlib import Path

from .locate import WINDOWS, esphome_python

GUARD = "ZS_TOOLS_PYTHON"


def ensure(argv) -> None:
    """Returns when this is already the tools' interpreter (or there is none); otherwise runs the script again with
    it and exits with its exit code."""
    if os.environ.get(GUARD):
        return
    target = esphome_python()
    # absolute(), not resolve(): a venv's python is a symbolic link to the system's, which must not count as equal.
    if target is None or not target.exists() or target.absolute() == Path(sys.executable).absolute():
        return
    os.environ[GUARD] = "1"
    command = [str(target), *argv]
    if WINDOWS:  # os.execv does not replace the process on Windows: run it and pass its exit code on
        sys.exit(subprocess.run(command).returncode)
    os.execv(str(target), command)

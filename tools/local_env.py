"""Settings of the local installation: .env at the repository root (not in git) over .env.example (in git), both
under the process environment. Lines are KEY=value; blank lines and lines starting with # are skipped, and quotes
around a value are dropped.

Usage from a tool: sys.path holds tools/, then `from local_env import local_env` and `local_env()["ZS_HA_HOST"]`."""
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def _read(path: Path) -> dict:
    values = {}
    if not path.is_file():
        return values
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        value = value.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in "\"'":
            value = value[1:-1]
        values[key.strip()] = value
    return values


def local_env() -> dict:
    values = _read(ROOT / ".env.example")
    values.update(_read(ROOT / ".env"))
    values.update({k: v for k, v in os.environ.items() if k in values})
    return values

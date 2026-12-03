"""Settings of the local installation: the process environment, then .env at the repository's root (not in git),
then .env.example (in git), the first that gives a value.

Files hold KEY=value lines; blank lines and lines starting with # are skipped, spaces around the key and the value
are dropped, and so are quotes around the whole value. A key set to an empty value counts as not set there: the next
source is read. The last line of a file wins when a key appears twice. Backslashes are kept as written
(ZS_HA_SAMBA=\\\\homeassistant.local).
"""
import os
import re
from pathlib import Path

from . import ROOT

# The keys whose value gives access to Home Assistant: never shown, never written by a tool, never passed to the
# toolchain's containers (zstool.toolchain), which need none of them.
SECRETS = ("ZS_HA_TOKEN", "ZS_HA_SMB_PASSWORD")

# The keys whose value in .env.example only shows the form (an address kept for documentation): a tool that needs
# one refuses it, rather than writing it, silently, where this machine's was expected.
EXAMPLE_ONLY = ("ZS_PC_HOST",)


def read_file(path: Path) -> dict:
    """The KEY=value pairs of one file, empty values included; {} when the file does not exist."""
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


def get(key: str, default: str | None = None, root: Path = ROOT, environ=None) -> str | None:
    """The value of key: from the environment, else .env, else .env.example, else default."""
    environ = os.environ if environ is None else environ
    if environ.get(key):
        return environ[key]
    for name in (".env", ".env.example"):
        value = read_file(root / name).get(key)
        if value:
            return value
    return default


def require(key: str, root: Path = ROOT, environ=None) -> str:
    """The value of key, or exits with the message the shell tools give; also when it is .env.example's value of a
    key of EXAMPLE_ONLY."""
    value = get(key, root=root, environ=environ)
    if value is None:
        raise SystemExit(f"{key} is not set (see .env.example)")
    if key in EXAMPLE_ONLY and origin(key, root=root, environ=environ) == ".env.example":
        raise SystemExit(f"{key}: {value} is .env.example's example, not this machine's: set yours in .env "
                         f"(tools/setup/settings.py set {key}=<value>, or /setup)")
    return value


def origin(key: str, root: Path = ROOT, environ=None) -> str | None:
    """Where the value of key comes from: "environment", ".env", ".env.example", or None."""
    environ = os.environ if environ is None else environ
    if environ.get(key):
        return "environment"
    for name in (".env", ".env.example"):
        if read_file(root / name).get(key):
            return name
    return None


def exposed(root: Path = ROOT) -> bool:
    """True when .env holds a secret and other accounts of this machine may read it (group or others; not checked on
    Windows, where the file's rights are those of the user's folder)."""
    path = root / ".env"
    if os.name == "nt" or not path.is_file():
        return False
    return bool(path.stat().st_mode & 0o077) and any(read_file(path).get(key) for key in SECRETS)


def without_secrets(text: str) -> str:
    """The lines of a .env without those that set a secret."""
    secret = re.compile(r"^\s*(" + "|".join(SECRETS) + r")\s*=")
    return "".join(line for line in text.splitlines(keepends=True) if not secret.match(line))

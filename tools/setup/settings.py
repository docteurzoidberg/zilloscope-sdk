#!/usr/bin/env python3
"""The keys of .env for /setup: shows them, adds or changes them, never shows nor writes a secret.

    tools/setup/settings.py show [KEY...]                 every key of .env.example, or the ones named
    tools/setup/settings.py set KEY=VALUE... [--replace]  adds them to .env (created if need be)

show: the value and where it comes from (environment, .env, .env.example, or not set); a secret only "set" or "not
set". set: a key absent from .env is added with its comment from .env.example; a key already there with another
value is refused unless --replace (the user agreed to the change); the rest of .env is kept as it is. A secret
(ZS_HA_TOKEN, ZS_HA_SMB_PASSWORD) is never written with a value: KEY= adds its empty line, for the user to paste
the value into .env themselves.
"""
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import zstool  # noqa: E402
from zstool import ROOT, env  # noqa: E402

SECRETS = env.SECRETS
USAGE = __doc__.split("\n\n")[1]


def show(keys, root: Path = ROOT) -> list:
    keys = keys or list(env.read_file(root / ".env.example"))
    lines = []
    for key in keys:
        origin = env.origin(key, root=root)
        if key in SECRETS:
            state = f"set ({origin})" if origin else "not set"
        elif origin:
            state = f"{env.get(key, root=root)}   ({origin})"
        else:
            state = "not set (the tools' default)"
        lines.append(f"{key:<20} {state}")
    return lines


def comment(key: str, root: Path = ROOT) -> list:
    """The comment lines just above key in .env.example."""
    lines = (root / ".env.example").read_text(encoding="utf-8").splitlines() if (root / ".env.example").is_file() \
        else []
    for index, line in enumerate(lines):
        if line.split("=", 1)[0].strip() == key and "=" in line:
            start = index
            while start > 0 and lines[start - 1].startswith("#"):
                start -= 1
            return lines[start:index]
    return []


def update(pairs, replace: bool = False, root: Path = ROOT) -> list:
    """Writes the pairs into .env; what was done, one line per key. Raises SystemExit, writing nothing, on a refusal."""
    path = root / ".env"
    text = path.read_text(encoding="utf-8") if path.is_file() else ""
    lines = text.splitlines()
    current = env.read_file(path)
    report, refused = [], []
    for key, value in pairs:
        if "\n" in value or "\r" in value:  # it would write a second line, another key
            refused.append(f"{key}: a value on one line")
            continue
        if key in SECRETS and value:
            refused.append(f"{key}: a secret is never written by /setup; the user pastes it into .env")
            continue
        shown = "…" if key in SECRETS else value
        if key in current:
            if current[key] == value:
                report.append(f"{key:<20} unchanged")
                continue
            if not replace:
                refused.append(f"{key}: .env has {'a value' if key in SECRETS else current[key]!r}, not {value!r}: "
                               "--replace once the user agreed")
                continue
            last = max(index for index, line in enumerate(lines) if line.split("=", 1)[0].strip() == key
                       and not line.lstrip().startswith("#"))
            lines[last] = f"{key}={value}"
            report.append(f"{key:<20} changed to {shown}")
        else:
            if lines and lines[-1].strip():
                lines.append("")
            lines += comment(key, root) + [f"{key}={value}"]
            report.append(f"{key:<20} added{'' if key in SECRETS else ' = ' + shown}")
    if refused:
        raise SystemExit("REFUSED (nothing written):\n  " + "\n  ".join(refused))
    if not text:
        lines = ["# This installation's settings (keys described in .env.example); written by /setup, yours to edit.",
                 ""] + lines
    if not path.exists() and os.name != "nt":  # created readable by this account only: a secret goes in it
        os.close(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return report


def main(argv) -> None:
    zstool.start(sys.argv, host=True)
    command, rest = (argv[0], argv[1:]) if argv else ("", [])
    if command == "show":
        print("\n".join(show(rest)))
    elif command == "set" and rest:
        replace = "--replace" in rest
        pairs = []
        for item in (item for item in rest if item != "--replace"):
            if "=" not in item:
                raise SystemExit(USAGE)
            key, value = item.split("=", 1)
            pairs.append((key.strip(), value.strip()))
        print("\n".join(update(pairs, replace)))
    else:
        raise SystemExit(USAGE)


if __name__ == "__main__":
    main(sys.argv[1:])

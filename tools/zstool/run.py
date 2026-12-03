"""Running the tools' commands: as a shell script with `set -e` would (output through, stop at the first failure
with its exit code), or into a log, with only the useful lines shown."""
import subprocess
import sys
from pathlib import Path


def run(args, quiet: bool = False, **options) -> None:
    """Runs a command; on failure, exits with its exit code. quiet drops its standard output (not its errors)."""
    args = [str(arg) for arg in args]
    if quiet:
        options.setdefault("stdout", subprocess.DEVNULL)
    try:
        code = subprocess.run(args, **options).returncode
    except FileNotFoundError:
        raise SystemExit(f"{args[0]}: command not found")
    if code != 0:
        sys.exit(code)


def logged(args, log: Path, **options) -> bool:
    """Runs a command with its whole output (standard and errors) into log; True when it succeeded."""
    log.parent.mkdir(parents=True, exist_ok=True)
    with log.open("w", encoding="utf-8", newline="\n") as out:
        try:
            return subprocess.run([str(arg) for arg in args], stdout=out, stderr=subprocess.STDOUT,
                                  **options).returncode == 0
        except FileNotFoundError:
            out.write(f"{args[0]}: command not found\n")
            return False


def output(args, timeout: float = 20, cwd=None) -> str | None:
    """The standard output (or errors, when empty) of a command, stripped; None when it cannot run, does not answer
    within timeout or fails: for versions and states, where an absent tool is an answer."""
    try:
        result = subprocess.run([str(arg) for arg in args], capture_output=True, text=True, encoding="utf-8",
                                errors="replace", timeout=timeout, cwd=cwd)
    except (OSError, subprocess.TimeoutExpired):
        return None
    if result.returncode != 0:
        return None
    return (result.stdout or result.stderr).strip()


def tail(log: Path, lines: int = 20) -> str:
    """The last lines of a log."""
    return "\n".join(log.read_text(encoding="utf-8", errors="replace").splitlines()[-lines:])

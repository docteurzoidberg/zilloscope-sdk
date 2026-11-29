"""Detached instances (the simulators): start one that outlives the session, tell whether it runs and for how long,
stop it with its children, and who holds a port. The local engine: processes of this machine, on Linux, macOS and
Windows. psutil, when installed, names the process that holds a port; without it, the tools only say the port is
taken.

An instance is a pid file (its first line: the pid of the process group's leader) next to its log."""
import errno
import os
import signal
import socket
import subprocess
import time
from pathlib import Path

from .locate import WINDOWS

try:
    import psutil
except ImportError:
    psutil = None

# The instances this process started: a child that died is a zombie until reaped, which os.kill(pid, 0) does not
# tell from a live one.
_started = {}


def start(argv, cwd: Path, environment: dict, log: Path, pid_file: Path) -> int:
    """Starts argv detached (its own session or process group, no terminal), output into log; writes and returns
    its pid."""
    pid_file.parent.mkdir(parents=True, exist_ok=True)
    pid_file.unlink(missing_ok=True)
    options = {"creationflags": subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP} if WINDOWS \
        else {"start_new_session": True}
    with log.open("wb") as out:
        process = subprocess.Popen([str(arg) for arg in argv], cwd=cwd, env=environment, stdin=subprocess.DEVNULL,
                                   stdout=out, stderr=subprocess.STDOUT, **options)
    pid_file.write_text(f"{process.pid}\n", encoding="utf-8")
    _started[process.pid] = process
    return process.pid


def alive(pid: int) -> bool:
    if pid in _started:
        return _started[pid].poll() is None
    if psutil is not None:
        return psutil.pid_exists(pid) and psutil.Process(pid).status() != psutil.STATUS_ZOMBIE
    if WINDOWS:
        output = subprocess.run(["tasklist", "/FI", f"PID eq {pid}", "/NH"], capture_output=True, text=True).stdout
        return str(pid) in output
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def running(pid_file: Path) -> int | None:
    """The pid of the instance of pid_file when it still runs."""
    try:
        pid = int(pid_file.read_text(encoding="utf-8").split()[0])
    except (OSError, ValueError, IndexError):
        return None
    return pid if alive(pid) else None


def group_alive(pid: int) -> bool:
    """True while a process of the instance's group (or tree, on Windows) remains."""
    if WINDOWS:
        return alive(pid)
    if pid in _started:
        _started[pid].poll()  # reaps the leader if it ended, so that only live members count
    try:
        os.killpg(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def stop(pid: int, done=lambda: True, timeout: float = 10.0) -> None:
    """Stops the instance and its children: asked first, then forced after timeout. done() is checked too (the
    ports freed, for instance) before it counts as stopped."""
    if WINDOWS:
        # taskkill /T without /F does not end a Node process without a window: the stop is forced.
        subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"], capture_output=True)
        return
    try:
        os.killpg(pid, signal.SIGTERM)
    except ProcessLookupError:
        return
    except PermissionError:
        os.kill(pid, signal.SIGTERM)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if not group_alive(pid) and done():
            return
        time.sleep(0.25)
    if group_alive(pid):
        try:
            os.killpg(pid, signal.SIGKILL)
        except ProcessLookupError:
            pass


def uptime(pid_file: Path) -> str:
    """How long the instance has run, as ps prints it: MM:SS, HH:MM:SS or D-HH:MM:SS (from its pid file, written
    when it started)."""
    seconds = int(time.time() - pid_file.stat().st_mtime)
    days, seconds = divmod(seconds, 86400)
    hours, seconds = divmod(seconds, 3600)
    minutes, seconds = divmod(seconds, 60)
    if days:
        return f"{days}-{hours:02}:{minutes:02}:{seconds:02}"
    if hours:
        return f"{hours:02}:{minutes:02}:{seconds:02}"
    return f"{minutes:02}:{seconds:02}"


# ---- ports


def tcp_listening(port: int) -> bool:
    """True when something accepts TCP connections on this port of this machine."""
    for host in ("127.0.0.1", "::1"):
        try:
            with socket.create_connection((host, port), timeout=0.5):
                return True
        except OSError:
            continue
    return False


def _owner(kind: str, port: int) -> int | None:
    if psutil is None:
        return None
    try:
        for connection in psutil.net_connections(kind=kind):
            if connection.laddr and connection.laddr.port == port and connection.pid \
                    and (kind == "udp" or connection.status == psutil.CONN_LISTEN):
                return connection.pid
    except psutil.AccessDenied:
        return None
    return None


def tcp_owner(port: int) -> int | None:
    """The pid listening on this TCP port, when psutil can tell."""
    return _owner("tcp", port)


def udp_taken(port: int) -> tuple:
    """(taken, pid) for a UDP port of this machine: pid when psutil can tell, else None."""
    pid = _owner("udp", port)
    if pid:
        return True, pid
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        try:
            probe.bind(("0.0.0.0", port))
        except OSError as error:
            return error.errno in (errno.EADDRINUSE, getattr(errno, "WSAEADDRINUSE", -1)), None
    return False, None


def command_line(pid: int, width: int = 80) -> str:
    """The command line of a process, when psutil can tell."""
    if psutil is None:
        return ""
    try:
        return " ".join(psutil.Process(pid).cmdline())[:width]
    except (psutil.NoSuchProcess, psutil.AccessDenied):
        return ""

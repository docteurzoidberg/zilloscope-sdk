"""Detached instances (the simulators): start one that outlives the session, tell whether it runs and for how long,
stop it with its children, and who holds a port. Two kinds, each with its state file in the instance's folder:
- Local: a process of this machine (Linux, macOS, Windows), server.pid (the pid of the process group's leader, and
  when it started: identity) next to its log server.log. A pid file left by a restart of the machine may name
  another process that took the same pid: its start differs, and the file counts as stale, so that nothing is
  stopped by mistake;
- Container: a detached container of the toolchain's image (ZS_TOOLCHAIN=docker), server.container (its name);
  its log is Docker's.
psutil, when installed, names the process that holds a port; without it, the tools only say the port is taken."""
import datetime
import errno
import os
import shutil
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
    pid_file.write_text(f"{process.pid} {identity(process.pid) or '-'}\n", encoding="utf-8")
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


def identity(pid: int) -> str | None:
    """When the process started, in a form that does not change while it runs, and differs for another process
    given the same pid later; None when it cannot be told. Linux's /proc (the boot's id and the start in clock ticks
    since the boot); else psutil's start time; else ps (macOS). Not psutil on Linux: it adds the boot time, which
    WSL moves by seconds while the machine runs, and the instance would seem gone while it still runs."""
    try:
        stat = Path(f"/proc/{pid}/stat")
        if stat.is_file():
            fields = stat.read_text(encoding="utf-8").rsplit(")", 1)[1].split()  # after the command's name
            boot = Path("/proc/sys/kernel/random/boot_id").read_text(encoding="utf-8").strip()
            return f"{boot}:{fields[19]}"  # field 22 of stat: the start time
        if psutil is not None:
            return f"{psutil.Process(pid).create_time():.2f}"
        if not WINDOWS and shutil.which("ps"):
            result = subprocess.run(["ps", "-o", "lstart=", "-p", str(pid)], capture_output=True, text=True)
            return "-".join(result.stdout.split()) or None
    except Exception:  # the process ended meanwhile, or the system says nothing: unknown
        return None
    return None


def running(pid_file: Path) -> int | None:
    """The pid of the instance of pid_file when it still runs: alive, and the same process as the one started
    (its identity, when the file has one)."""
    try:
        words = pid_file.read_text(encoding="utf-8").split()
        pid = int(words[0])
    except (OSError, ValueError, IndexError):
        return None
    if not alive(pid):
        return None
    noted = words[1] if len(words) > 1 and words[1] != "-" else None
    if noted is not None:
        now = identity(pid)
        # Another process took the pid (the machine restarted). Two identities of different forms (a pid file
        # written by an older version of the tools) cannot be compared: the process counts as the same.
        if now is not None and now != noted and (":" in now) == (":" in noted):
            return None
    return pid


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
    return elapsed(time.time() - pid_file.stat().st_mtime)


def elapsed(seconds: float) -> str:
    seconds = int(seconds)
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


# ---- the two kinds of instances


class Local:
    """A detached process of this machine."""

    def __init__(self, folder: Path):
        self.pid_file, self.log = folder / "server.pid", folder / "server.log"

    def running(self) -> str | None:
        """How to name it while it runs ("pid 123"), else None."""
        pid = running(self.pid_file)
        return f"pid {pid}" if pid else None

    def start(self, argv, cwd: Path, environment: dict) -> None:
        start(argv, cwd, environment, self.log, self.pid_file)

    def stop(self, done=lambda: True) -> None:
        pid = running(self.pid_file)
        if pid:
            stop(pid, done)
        self.forget()

    def forget(self) -> None:
        self.pid_file.unlink(missing_ok=True)

    def uptime(self) -> str:
        return uptime(self.pid_file)

    def tail(self, lines: int) -> str:
        from .run import tail
        return tail(self.log, lines)


class Container:
    """A detached container of the toolchain's image, by its name."""

    def __init__(self, folder: Path, name: str):
        self.file = folder / "server.container"
        self.name = self.file.read_text(encoding="utf-8").strip() if self.file.is_file() else name

    def _inspect(self, field: str) -> str | None:
        result = subprocess.run(["docker", "inspect", "--format", field, self.name], capture_output=True, text=True,
                                timeout=60)
        return result.stdout.strip() if result.returncode == 0 else None

    def running(self) -> str | None:
        if not self.file.is_file() or shutil.which("docker") is None:
            return None
        return f"container {self.name}" if self._inspect("{{.State.Running}}") == "true" else None

    def start(self, command, environment: dict) -> None:
        """command: the docker run -d line (zstool.toolchain.image_command), which names the settings it passes;
        their values come from environment, docker's own."""
        subprocess.run(["docker", "rm", "-f", self.name], capture_output=True, timeout=60)  # an old one, stopped
        result = subprocess.run([str(arg) for arg in command], capture_output=True, text=True, env=environment,
                                timeout=300)
        if result.returncode != 0:
            raise SystemExit(f"docker run failed: {(result.stderr.strip().splitlines() or ['?'])[-1]}")
        self.file.parent.mkdir(parents=True, exist_ok=True)
        self.file.write_text(self.name + "\n", encoding="utf-8")

    def stop(self, done=lambda: True) -> None:
        subprocess.run(["docker", "stop", "--time", "10", self.name], capture_output=True, timeout=60)
        self.forget()

    def forget(self) -> None:
        """Its state, and the container itself when it stopped (kept until now for its log)."""
        if self.file.is_file() and shutil.which("docker"):
            subprocess.run(["docker", "rm", "-f", self.name], capture_output=True, timeout=60)
        self.file.unlink(missing_ok=True)

    def uptime(self) -> str:
        started = self._inspect("{{.State.StartedAt}}") or ""
        try:
            moment = datetime.datetime.fromisoformat(started[:19]).replace(tzinfo=datetime.timezone.utc)
        except ValueError:
            return "?"
        return elapsed((datetime.datetime.now(datetime.timezone.utc) - moment).total_seconds())

    def tail(self, lines: int) -> str:
        result = subprocess.run(["docker", "logs", "--tail", str(lines), self.name], stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", timeout=60)
        return result.stdout.rstrip("\n")

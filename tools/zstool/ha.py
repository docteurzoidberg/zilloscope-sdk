"""Copying files to Home Assistant: the card and the mirror modules into /config/www/zilloscope/ (share "config"),
the add-on into /addons/zilloscope_cast/ (share "addons"). The method is ZS_HA_COPY (environment or .env):

    unc         Windows: the Samba share by its UNC path, credentials kept by Windows (ZS_HA_SAMBA)
    mount       a folder that holds config/ and addons/: the shares mounted by the system, or Home Assistant on
                this machine (ZS_HA_MOUNT)
    smb         the Samba share with a user and a password (ZS_HA_SAMBA, ZS_HA_SMB_USER, ZS_HA_SMB_PASSWORD;
                smbprotocol)
    ssh         the SSH add-on, with the user's key (ZS_HA_SSH, user@host or user@host:port)
    manual      nothing is copied: the tools say which files go where (the documentation describes it)
    auto        (or empty) the first that applies, in this order

Every method answers the same calls: where (the folder as the user names it), hashes (SHA-256 of files there),
put (copies files, creating folders), listing (files and sizes, of a folder that exists), remove (files). manual answers none of them but where.

put writes each file under a temporary name (TEMPORARY appended), then renames it over the old one: a copy cut
halfway leaves the old file whole, never a truncated one that Home Assistant would serve or build. The files go in
the order given: a caller puts first what the others depend on (the modules before the card, the binaries before
config.yaml)."""
import hashlib
import importlib.util
import os
import shlex
import shutil
import subprocess
from pathlib import Path, PurePosixPath

from . import env
from .locate import WINDOWS

METHODS = ("unc", "mount", "smb", "ssh", "manual")
TEMPORARY = ".zs-partial"
DOC_CARD = "the documentation, Home Assistant: The card (user/home-assistant/card)"
DOC_ADDON = "the documentation, Home Assistant: The Cast add-on (user/home-assistant/cast-addon)"


class Folder:
    """A folder on Home Assistant: a share and a path in it, e.g. Folder("config", "www/zilloscope")."""

    def __init__(self, share: str, path: str):
        self.share, self.path = share, path

    @property
    def absolute(self) -> str:
        return f"/{self.share}/{self.path}/"


def samba_host() -> str | None:
    """The host of ZS_HA_SAMBA, written \\\\host or //host."""
    value = env.get("ZS_HA_SAMBA")
    return value.strip("\\/") if value else None


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def available() -> list:
    """The methods this machine could use (for tools/doctor.py and /setup), whether or not they are set up."""
    methods = []
    if WINDOWS:
        methods.append("unc")
    mount = env.get("ZS_HA_MOUNT")
    if mount and Path(mount).expanduser().is_dir():
        methods.append("mount")
    if importlib.util.find_spec("smbprotocol") is not None:
        methods.append("smb")
    if shutil.which("ssh"):
        methods.append("ssh")
    methods.append("manual")
    return methods


def chosen() -> str:
    """The method to use: ZS_HA_COPY, or with auto the first that is set up."""
    setting = env.get("ZS_HA_COPY", "auto")
    if setting != "auto":
        if setting not in METHODS:
            raise SystemExit(f"ZS_HA_COPY={setting}: expected auto or one of {', '.join(METHODS)}")
        return setting
    mount = env.get("ZS_HA_MOUNT")
    # .env.example's ZS_HA_SAMBA is an example, not a share that this machine reaches: unc only if set here
    if WINDOWS and samba_host() and env.origin("ZS_HA_SAMBA") != ".env.example":
        return "unc"
    if mount and Path(mount).expanduser().is_dir():
        return "mount"
    if env.get("ZS_HA_SMB_USER") and env.get("ZS_HA_SMB_PASSWORD") and importlib.util.find_spec("smbprotocol"):
        return "smb"
    if env.get("ZS_HA_SSH"):
        return "ssh"
    return "manual"


def copier(method: str | None = None):
    method = method or chosen()
    return {"unc": Unc, "mount": Mount, "smb": Smb, "ssh": Ssh, "manual": Manual}[method]()


# ---- the methods


class Manual:
    name = "manual"
    automatic = False

    def where(self, folder: Folder) -> str:
        return folder.absolute


class _Files:
    """A method that reaches the files by paths: unc, mount, smb (by its own file functions)."""
    automatic = True

    def path(self, folder: Folder, name: str = "") -> str:
        raise NotImplementedError

    def where(self, folder: Folder) -> str:
        return self.path(folder)

    def hashes(self, folder: Folder, names) -> dict:
        found = {}
        for name in names:
            path = self.path(folder, name)
            found[name] = sha256(self.read(path)) if self.exists(path) else None
        return found

    def put(self, folder: Folder, source: Path, names) -> None:
        for name in names:
            target = self.path(folder, name)
            self.makedirs(self.parent(target))
            self.write(target + TEMPORARY, (source / name).read_bytes())
            self.replace(target + TEMPORARY, target)

    def listing(self, folder: Folder) -> list:
        return sorted(self.walk(self.path(folder)))

    def remove(self, folder: Folder, names) -> None:
        for name in names:
            self.unlink(self.path(folder, name))


class _Local(_Files):
    """unc and mount: the files are reached by the system's own file functions."""

    def root(self) -> Path:
        raise NotImplementedError

    def path(self, folder: Folder, name: str = "") -> str:
        path = self.root() / folder.share / PurePosixPath(folder.path)
        return str(path / PurePosixPath(name)) if name else str(path)

    def exists(self, path):
        return Path(path).is_file()

    def read(self, path):
        return Path(path).read_bytes()

    def write(self, path, data):
        Path(path).write_bytes(data)

    def replace(self, path, target):
        os.replace(path, target)

    def unlink(self, path):
        Path(path).unlink()

    def parent(self, path):
        return str(Path(path).parent)

    def makedirs(self, path):
        Path(path).mkdir(parents=True, exist_ok=True)

    def walk(self, top):
        top = Path(top)
        return [(path.relative_to(top).as_posix(), path.stat().st_size) for path in top.rglob("*") if path.is_file()]


class Unc(_Local):
    name = "unc"

    def root(self) -> Path:
        host = samba_host()
        if not host:
            raise SystemExit("ZS_HA_SAMBA is not set (see .env.example)")
        return Path(f"\\\\{host}")


class Mount(_Local):
    name = "mount"

    def root(self) -> Path:
        mount = env.get("ZS_HA_MOUNT")
        if not mount or not Path(mount).expanduser().is_dir():
            raise SystemExit(f"ZS_HA_MOUNT={mount or ''}: not a folder (see .env.example)")
        return Path(mount).expanduser()


class Smb(_Files):
    name = "smb"

    def __init__(self):
        try:
            import smbclient
        except ImportError:
            raise SystemExit("smbprotocol is missing: pip install -r tools/requirements.txt in the tools' venv")
        host, user, password = samba_host(), env.get("ZS_HA_SMB_USER"), env.get("ZS_HA_SMB_PASSWORD")
        if not (host and user and password):
            raise SystemExit("ZS_HA_SAMBA, ZS_HA_SMB_USER and ZS_HA_SMB_PASSWORD must be set (see .env.example)")
        self.client, self.host = smbclient, host
        smbclient.register_session(host, username=user, password=password)

    def path(self, folder: Folder, name: str = "") -> str:
        parts = [f"\\\\{self.host}", folder.share, *folder.path.split("/"), *(name.split("/") if name else [])]
        return "\\".join(parts)

    def exists(self, path):
        return self.client.path.isfile(path)

    def read(self, path):
        with self.client.open_file(path, mode="rb") as file:
            return file.read()

    def write(self, path, data):
        with self.client.open_file(path, mode="wb") as file:
            file.write(data)

    def replace(self, path, target):
        self.client.replace(path, target)

    def unlink(self, path):
        self.client.remove(path)

    def parent(self, path):
        return path.rsplit("\\", 1)[0]

    def makedirs(self, path):
        self.client.makedirs(path, exist_ok=True)

    def walk(self, top):
        found = []
        for directory, _, files in self.client.walk(top):
            for name in files:
                path = f"{directory}\\{name}"
                found.append((path[len(top) + 1:].replace("\\", "/"), self.client.stat(path).st_size))
        return found


class Ssh:
    name = "ssh"
    automatic = True

    def __init__(self):
        value = env.get("ZS_HA_SSH")
        if not value:
            raise SystemExit("ZS_HA_SSH is not set: user@host or user@host:port (see .env.example)")
        destination, _, port = value.partition(":")
        self.destination, self.port = destination, port or "22"

    def run(self, command: str, data: bytes | None = None, check: bool = True) -> str:
        result = subprocess.run(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10", "-p", self.port,
                                 self.destination, command], input=data, capture_output=True)
        if check and result.returncode != 0:
            raise SystemExit(f"ssh {self.destination}: {result.stderr.decode(errors='replace').strip()}")
        return result.stdout.decode(errors="replace")

    def path(self, folder: Folder, name: str = "") -> str:
        return f"/{folder.share}/{folder.path}" + (f"/{name}" if name else "")

    def where(self, folder: Folder) -> str:
        return f"{self.destination}:{self.path(folder)}"

    def hashes(self, folder: Folder, names) -> dict:
        names = list(names)
        # sha256sum prints the files it finds and complains about the others: its exit code does not matter.
        output = self.run(f"cd {shlex.quote(self.path(folder))} 2>/dev/null && sha256sum "
                          + " ".join(shlex.quote(name) for name in names), check=False)
        found = {name: None for name in names}
        for line in output.splitlines():
            digest, _, name = line.partition("  ")
            if name in found:
                found[name] = digest
        return found

    def put(self, folder: Folder, source: Path, names) -> None:
        for name in names:
            target = self.path(folder, name)
            partial = shlex.quote(target + TEMPORARY)
            self.run(f"mkdir -p {shlex.quote(str(PurePosixPath(target).parent))} && cat > {partial} && "
                     f"chmod {oct((source / name).stat().st_mode & 0o777)[2:]} {partial} && "
                     f"mv -f {partial} {shlex.quote(target)}",
                     data=(source / name).read_bytes())

    def remove(self, folder: Folder, names) -> None:
        self.run("rm -- " + " ".join(shlex.quote(self.path(folder, name)) for name in names))

    def listing(self, folder: Folder) -> list:
        output = self.run(f"cd {shlex.quote(self.path(folder))} && find . -type f -exec wc -c {{}} +")
        found = []
        for line in output.splitlines():
            size, _, name = line.strip().partition(" ")
            if name.startswith("./"):
                found.append((name[2:], int(size)))
        return sorted(found)

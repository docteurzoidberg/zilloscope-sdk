"""Unit tests of the copy to Home Assistant (tools/zstool/ha.py) and of deploy_card.py's arguments:

    python3 -m unittest discover -s tests/tools
"""
import sys
import unittest
from pathlib import Path
from unittest import mock

from helpers import temporary_folder

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from deploy_card import parse  # noqa: E402
from zstool import ha  # noqa: E402


def settings(values):
    """A stand-in for zstool.env.get that knows only values."""
    return lambda key, default=None, **_: values.get(key) or default


def origins(values, example=()):
    """A stand-in for zstool.env.origin: the keys of example come from .env.example, the others from .env."""
    return lambda key, **_: (".env.example" if key in example else ".env") if values.get(key) else None


class Chosen(unittest.TestCase):
    def chosen(self, values, windows=False, smbprotocol=True, example=()):
        with mock.patch.object(ha.env, "get", settings(values)), mock.patch.object(ha, "WINDOWS", windows), \
                mock.patch.object(ha.env, "origin", origins(values, example)), \
                mock.patch.object(ha.importlib.util, "find_spec", lambda name: object() if smbprotocol else None):
            return ha.chosen()

    def test_explicit(self):
        self.assertEqual(self.chosen({"ZS_HA_COPY": "ssh"}), "ssh")
        with self.assertRaises(SystemExit):
            self.chosen({"ZS_HA_COPY": "powershell"})

    def test_auto_order(self):
        folder = temporary_folder()
        smb = {"ZS_HA_SAMBA": "\\\\ha", "ZS_HA_SMB_USER": "u", "ZS_HA_SMB_PASSWORD": "p"}
        self.assertEqual(self.chosen({"ZS_HA_SAMBA": "\\\\ha"}, windows=True), "unc")
        self.assertEqual(self.chosen({**smb, "ZS_HA_MOUNT": folder}), "mount")
        self.assertEqual(self.chosen(smb), "smb")
        self.assertEqual(self.chosen(smb, smbprotocol=False), "manual")
        self.assertEqual(self.chosen({"ZS_HA_SSH": "root@ha"}), "ssh")
        self.assertEqual(self.chosen({"ZS_HA_SAMBA": "\\\\ha"}), "manual")  # no password, not Windows
        # Windows with .env.example's share only: not unc, the next method set up
        example = {"ZS_HA_SAMBA": "\\\\homeassistant.local"}
        self.assertEqual(self.chosen(example, windows=True, example={"ZS_HA_SAMBA"}), "manual")
        self.assertEqual(self.chosen({**example, "ZS_HA_SSH": "root@ha"}, windows=True, example={"ZS_HA_SAMBA"}), "ssh")

    def test_samba_host(self):
        for value in ("\\\\homeassistant.local", "//homeassistant.local/", "homeassistant.local"):
            with mock.patch.object(ha.env, "get", settings({"ZS_HA_SAMBA": value})):
                self.assertEqual(ha.samba_host(), "homeassistant.local")


class MountRoundTrip(unittest.TestCase):
    def test_put_hashes_listing(self):
        mount, source = Path(temporary_folder()), Path(temporary_folder())
        (source / "bin").mkdir()
        (source / "a.txt").write_bytes(b"one")
        (source / "bin" / "b").write_bytes(b"two!")
        folder = ha.Folder("addons", "zilloscope_cast")
        with mock.patch.object(ha.env, "get", settings({"ZS_HA_MOUNT": str(mount)})):
            method = ha.copier("mount")
            self.assertEqual(method.hashes(folder, ["a.txt"]), {"a.txt": None})
            method.put(folder, source, ["a.txt", "bin/b"])
            self.assertEqual(method.hashes(folder, ["a.txt", "bin/b"]),
                             {"a.txt": ha.sha256(b"one"), "bin/b": ha.sha256(b"two!")})
            self.assertEqual(method.listing(folder), [("a.txt", 3), ("bin/b", 4)])
            self.assertEqual(Path(method.where(folder)), mount / "addons" / "zilloscope_cast")
            method.remove(folder, ["bin/b"])
            self.assertEqual(method.listing(folder), [("a.txt", 3)])

    def test_put_is_whole_or_nothing(self):
        mount, source = Path(temporary_folder()), Path(temporary_folder())
        (source / "a.js").write_bytes(b"new")
        folder = ha.Folder("config", "www/zilloscope")
        with mock.patch.object(ha.env, "get", settings({"ZS_HA_MOUNT": str(mount)})):
            method = ha.copier("mount")
            target = Path(method.path(folder, "a.js"))
            target.parent.mkdir(parents=True)
            target.write_bytes(b"old")
            # The copy stops while it writes: the old file is still whole, nothing half written in its place
            with mock.patch.object(ha.Path, "write_bytes", side_effect=OSError("connection lost")):
                with self.assertRaises(OSError):
                    method.put(folder, source, ["a.js"])
            self.assertEqual(target.read_bytes(), b"old")
            method.put(folder, source, ["a.js"])
            self.assertEqual(target.read_bytes(), b"new")
            self.assertEqual(method.listing(folder), [("a.js", 3)])  # no temporary file left

    def test_manual(self):
        method = ha.copier("manual")
        self.assertFalse(method.automatic)
        self.assertEqual(method.where(ha.Folder("config", "www/zilloscope")), "/config/www/zilloscope/")


class SshCommands(unittest.TestCase):
    """The ssh method: the commands it builds, and how it reads sha256sum and wc -c."""
    FOLDER = ha.Folder("config", "www/zilloscope")

    def ssh(self, answer: str = ""):
        calls = []

        def run(args, input=None, capture_output=False):
            calls.append((args, input))
            return mock.Mock(returncode=0, stdout=answer.encode(), stderr=b"")

        with mock.patch.object(ha.env, "get", settings({"ZS_HA_SSH": "root@ha.lan:2222"})):
            method = ha.Ssh()
        patch = mock.patch.object(ha.subprocess, "run", run)
        patch.start()
        self.addCleanup(patch.stop)
        return method, calls

    def test_destination_port_and_timeouts(self):
        method, calls = self.ssh()
        method.run("true")
        args = calls[0][0]
        self.assertEqual(args[:2], ["ssh", "-o"])
        self.assertIn("ConnectTimeout=10", args)
        self.assertIn("BatchMode=yes", args)
        self.assertEqual(args[args.index("-p") + 1:], ["2222", "root@ha.lan", "true"])
        self.assertEqual(method.where(self.FOLDER), "root@ha.lan:/config/www/zilloscope")

    def test_hashes_of_the_files_found(self):
        method, calls = self.ssh("a" * 64 + "  card.js\n" + "b" * 64 + "  my file.js\n")
        found = method.hashes(self.FOLDER, ["card.js", "my file.js", "absent.js"])
        self.assertEqual(found, {"card.js": "a" * 64, "my file.js": "b" * 64, "absent.js": None})
        self.assertIn("'my file.js'", calls[0][0][-1])  # quoted for the remote shell

    def test_put_writes_aside_then_renames(self):
        source = Path(temporary_folder())
        (source / "card.js").write_bytes(b"code")
        method, calls = self.ssh()
        method.put(self.FOLDER, source, ["card.js"])
        command, data = calls[0][0][-1], calls[0][1]
        self.assertEqual(data, b"code")
        self.assertIn("cat > /config/www/zilloscope/card.js" + ha.TEMPORARY, command)
        self.assertTrue(command.endswith(f"mv -f /config/www/zilloscope/card.js{ha.TEMPORARY} "
                                         f"/config/www/zilloscope/card.js"))

    def test_remove_quotes_the_names(self):
        method, calls = self.ssh()
        method.remove(self.FOLDER, ["assets/a-1", "my file"])
        self.assertEqual(calls[0][0][-1],
                         "rm -- /config/www/zilloscope/assets/a-1 '/config/www/zilloscope/my file'")

    def test_listing_from_wc(self):
        method, _ = self.ssh("   12 ./card.js\n  300 ./sub/mod.js\n  312 total\n")
        self.assertEqual(method.listing(self.FOLDER), [("card.js", 12), ("sub/mod.js", 300)])


class SmbPaths(unittest.TestCase):
    def test_unc_path(self):
        method = object.__new__(ha.Smb)  # without a session
        method.host = "ha.lan"
        folder = ha.Folder("addons", "zilloscope_cast/bin")
        self.assertEqual(method.path(folder), r"\\ha.lan\addons\zilloscope_cast\bin")
        self.assertEqual(method.path(folder, "sub/relay"), r"\\ha.lan\addons\zilloscope_cast\bin\sub\relay")
        self.assertEqual(method.parent(method.path(folder, "relay")), r"\\ha.lan\addons\zilloscope_cast\bin")


class DeployCardArguments(unittest.TestCase):
    known = {"alpha": None, "beta": None, "testbed": None}

    def test_defaults(self):
        self.assertEqual(parse([], self.known), (False, True, ["alpha", "beta"]))

    def test_options(self):
        self.assertEqual(parse(["--dry-run", "--no-build", "beta"], self.known), (True, False, ["beta"]))

    def test_refused(self):
        for argv in (["testbed"], ["--force"]):
            with self.assertRaises(SystemExit):
                parse(argv, self.known)


if __name__ == "__main__":
    unittest.main()

"""Unit tests of the copy to Home Assistant (tools/zstool/ha.py) and of deploy_card.py's arguments:

    python3 -m unittest discover -s tests/tools
"""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from deploy_card import parse  # noqa: E402
from zstool import ha  # noqa: E402


def settings(values):
    """A stand-in for zstool.env.get that knows only values."""
    return lambda key, default=None, **_: values.get(key) or default


class Chosen(unittest.TestCase):
    def chosen(self, values, windows=False, smbprotocol=True):
        with mock.patch.object(ha.env, "get", settings(values)), mock.patch.object(ha, "WINDOWS", windows), \
                mock.patch.object(ha.importlib.util, "find_spec", lambda name: object() if smbprotocol else None):
            return ha.chosen()

    def test_explicit(self):
        self.assertEqual(self.chosen({"ZS_HA_COPY": "ssh"}), "ssh")
        with self.assertRaises(SystemExit):
            self.chosen({"ZS_HA_COPY": "powershell"})

    def test_auto_order(self):
        folder = tempfile.mkdtemp()
        smb = {"ZS_HA_SAMBA": "\\\\ha", "ZS_HA_SMB_USER": "u", "ZS_HA_SMB_PASSWORD": "p"}
        self.assertEqual(self.chosen({"ZS_HA_SAMBA": "\\\\ha"}, windows=True), "unc")
        self.assertEqual(self.chosen({**smb, "ZS_HA_MOUNT": folder}), "mount")
        self.assertEqual(self.chosen(smb), "smb")
        self.assertEqual(self.chosen(smb, smbprotocol=False), "manual")
        self.assertEqual(self.chosen({"ZS_HA_SSH": "root@ha"}), "ssh")
        self.assertEqual(self.chosen({"ZS_HA_SAMBA": "\\\\ha"}), "manual")  # no password, not Windows

    def test_samba_host(self):
        for value in ("\\\\homeassistant.local", "//homeassistant.local/", "homeassistant.local"):
            with mock.patch.object(ha.env, "get", settings({"ZS_HA_SAMBA": value})):
                self.assertEqual(ha.samba_host(), "homeassistant.local")


class MountRoundTrip(unittest.TestCase):
    def test_put_hashes_listing(self):
        mount, source = Path(tempfile.mkdtemp()), Path(tempfile.mkdtemp())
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

    def test_manual(self):
        method = ha.copier("manual")
        self.assertFalse(method.automatic)
        self.assertEqual(method.where(ha.Folder("config", "www/zilloscope")), "/config/www/zilloscope/")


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

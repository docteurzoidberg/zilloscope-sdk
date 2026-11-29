"""Unit tests of the tools' shared code (tools/zstool), with the standard library only:

    python3 -m unittest discover -s tests/tools
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from build_wasm import parse  # noqa: E402
from zstool import ROOT, env, locate  # noqa: E402
from zstool.displays import displays  # noqa: E402
from zstool.doctor import expected_versions, satisfies  # noqa: E402


class Env(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        (self.root / ".env.example").write_text(
            "# comment\nA=example\nB=example\nC=\nQ=\"quoted value\"\nW=\\\\host\nD=first\nD=last\n", encoding="utf-8")
        (self.root / ".env").write_text("B = local \nC=local\nE=\n", encoding="utf-8")

    def get(self, key, environ=None, default=None):
        return env.get(key, default, root=self.root, environ=environ or {})

    def test_precedence(self):
        self.assertEqual(self.get("A"), "example")
        self.assertEqual(self.get("B"), "local")
        self.assertEqual(self.get("B", {"B": "environment"}), "environment")

    def test_empty_means_not_set(self):
        self.assertEqual(self.get("C"), "local")            # empty in .env.example, set in .env
        self.assertEqual(self.get("A", {"A": ""}), "example")  # empty in the environment
        self.assertIsNone(self.get("E"))
        self.assertEqual(self.get("E", default="fallback"), "fallback")

    def test_values_as_written(self):
        self.assertEqual(self.get("Q"), "quoted value")
        self.assertEqual(self.get("W"), "\\\\host")
        self.assertEqual(self.get("D"), "last")

    def test_require_and_origin(self):
        with self.assertRaises(SystemExit):
            env.require("MISSING", root=self.root, environ={})
        self.assertEqual(env.origin("A", root=self.root, environ={}), ".env.example")
        self.assertEqual(env.origin("B", root=self.root, environ={}), ".env")
        self.assertEqual(env.origin("B", root=self.root, environ={"B": "x"}), "environment")

    def test_settings(self):
        values = env.settings(root=self.root, environ={})
        self.assertEqual(values["B"], "local")
        self.assertNotIn("E", values)


class Displays(unittest.TestCase):
    def test_projects_then_testbed(self):
        root = Path(tempfile.mkdtemp())
        for project in ("zeta", "alpha"):
            devices = root / "projects" / project / "esphome" / "devices"
            devices.mkdir(parents=True)
            (devices / f"{project}.yaml").write_text("", encoding="utf-8")
            (devices / f"{project}-esp32.yaml").write_text("", encoding="utf-8")  # hardware: not a display
        (root / "projects" / "notes").mkdir()
        testbed = root / "tests" / "esphome" / "devices"
        testbed.mkdir(parents=True)
        (testbed / "testbed.yaml").write_text("", encoding="utf-8")
        self.assertEqual(list(displays(root)), ["alpha", "zeta", "testbed"])

    def test_repository(self):
        self.assertIn("testbed", displays(ROOT))


class BuildWasmArguments(unittest.TestCase):
    known = {"alpha": None, "beta": None, "testbed": None}

    def test_defaults(self):
        self.assertEqual(parse([], self.known), (["alpha", "beta", "testbed"], ("sim", "web")))

    def test_names_and_part(self):
        self.assertEqual(parse(["beta", "web"], self.known), (["beta"], ("web",)))
        self.assertEqual(parse(["sim", "alpha", "web"], self.known), (["alpha"], ("web",)))

    def test_unknown(self):
        with self.assertRaises(SystemExit) as raised:
            parse(["gamma"], self.known)
        self.assertIn("unknown display: gamma", str(raised.exception))


class Locate(unittest.TestCase):
    def test_cache_dir(self):
        with mock.patch.dict(os.environ, {"XDG_CACHE_HOME": "/tmp/xdg"}), mock.patch.object(locate, "WINDOWS", False):
            self.assertEqual(locate.cache_dir(), Path("/tmp/xdg/zilloscope"))
        with mock.patch.dict(os.environ, {"LOCALAPPDATA": "C:/Users/u/AppData/Local"}), \
                mock.patch.object(locate, "WINDOWS", True):
            self.assertEqual(locate.cache_dir(), Path("C:/Users/u/AppData/Local/zilloscope"))


class Versions(unittest.TestCase):
    def test_satisfies(self):
        self.assertTrue(satisfies("22.18.0", ">=22.12"))
        self.assertFalse(satisfies("22.11.9", ">=22.12"))
        self.assertTrue(satisfies("1.100.0", "1.100"))
        self.assertFalse(satisfies("1.99.2", "1.100"))
        self.assertTrue(satisfies("2026.11.1", "2026.11.1"))
        self.assertIsNone(satisfies("1.0", None))

    def test_expected_versions(self):
        expected = expected_versions(ROOT)
        self.assertRegex(expected["esphome"], r"^\d{4}\.\d+\.\d+$")
        self.assertTrue(expected["node"].startswith(">="))



class DoctorDocker(unittest.TestCase):
    def test_build_tools_come_from_the_image(self):
        from unittest import mock
        from zstool import doctor
        image = {name: {"found": True, "optional": False, "version": "1", "path": "/opt/x", "expected": None,
                        "ok": None, "hint": None, "where": "local"} for name in doctor.BUILD}
        with mock.patch("zstool.toolchain.image_tools", return_value=image):
            tools = doctor.tools({}, docker=True, copy="smb")
        self.assertEqual({name for name, tool in tools.items() if tool["where"] == "image"}, set(doctor.BUILD))
        self.assertEqual(tools["git"]["where"], "local")
        self.assertFalse(tools["docker"]["optional"])
        self.assertFalse(tools["smbprotocol"]["optional"])  # the copy method needs it

    def test_without_the_image(self):
        from unittest import mock
        from zstool import doctor
        with mock.patch("zstool.toolchain.image_tools", return_value=None):
            tools = doctor.tools({}, docker=True, copy="manual")
        self.assertFalse(tools["node"]["found"])
        self.assertEqual(tools["node"]["hint"], "tools/toolchain.py build-image")
        self.assertTrue(tools["smbprotocol"]["optional"])

    def test_local_where_unsupported(self):  # D3: Windows and macOS, ZS_TOOLCHAIN=local
        from unittest import mock
        from zstool import doctor
        with mock.patch("zstool.toolchain.DOCKER_ONLY", True), mock.patch("shutil.which", return_value=None), \
                mock.patch("zstool.locate.esphome_python", return_value=None), \
                mock.patch("zstool.locate.emsdk_dir", return_value=None):
            tools = doctor.tools({}, docker=False, copy="manual")
        self.assertEqual(tools["cmake"]["hint"], doctor.UNSUPPORTED)
        self.assertEqual(tools["emsdk"]["hint"], doctor.UNSUPPORTED)
        self.assertNotEqual(tools["git"]["hint"], doctor.UNSUPPORTED)
        self.assertFalse(tools["docker"]["optional"])


if __name__ == "__main__":
    unittest.main()

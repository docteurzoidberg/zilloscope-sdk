"""Unit tests of tools/build_addon.py (the version of the add-on's config.yaml):

    python3 -m unittest discover -s tests/tools
"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

import build_addon  # noqa: E402
from build_addon import bump, version  # noqa: E402


class Version(unittest.TestCase):
    def test_bump(self):
        config = Path(tempfile.mkdtemp()) / "config.yaml"
        config.write_text('name: Zilloscope Cast\nversion: "0.1.9"\nslug: zilloscope_cast\n', encoding="utf-8")
        self.assertEqual(bump(config), ("0.1.9", "0.1.10"))
        self.assertEqual(version(config), "0.1.10")
        self.assertEqual(config.read_text(encoding="utf-8"),
                         'name: Zilloscope Cast\nversion: "0.1.10"\nslug: zilloscope_cast\n')

    def test_repository(self):
        self.assertRegex(version(Path(__file__).resolve().parents[2] / "addon/zilloscope_cast/config.yaml"),
                         r"^\d+\.\d+\.\d+$")


class Reproducible(unittest.TestCase):
    def test_paths_rewritten_and_rust_linker(self):
        environ = build_addon.reproducible({"CARGO_HOME": "/home/me/.cargo"})
        flags = environ["CARGO_TARGET_X86_64_UNKNOWN_LINUX_MUSL_RUSTFLAGS"]
        self.assertIn(f"--remap-path-prefix={build_addon.WORKSPACE}=/zilloscope/addon", flags)
        self.assertIn("--remap-path-prefix=/home/me/.cargo=/cargo", flags)
        self.assertEqual(environ["CARGO_TARGET_X86_64_UNKNOWN_LINUX_MUSL_LINKER"], "rust-lld")

if __name__ == "__main__":
    unittest.main()

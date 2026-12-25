"""tools/new_display.py: the skeleton it writes, and that it still compiles against the core (a change of Effect::render
or Canvas::text would otherwise show only at the next new display).

    python3 -m unittest discover -s tests/tools
"""
import json
import shutil
import subprocess
import sys
import unittest
from pathlib import Path

from helpers import temporary_folder

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import new_display  # noqa: E402


def generate(root: Path, *args) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(ROOT / "tools" / "new_display.py"), *args, "--root", str(root)],
                          capture_output=True, text=True)


def compiler() -> str | None:
    return next((found for found in map(shutil.which, ("c++", "g++", "clang++")) if found), None)


class Skeleton(unittest.TestCase):
    def setUp(self):
        self.root = Path(temporary_folder())

    def test_writes_the_project_and_refuses_it_twice(self):
        result = generate(self.root, "skel", "--size", "16x8", "--title", "Zillo's test")
        self.assertEqual(result.returncode, 0, result.stderr)
        project = self.root / "projects" / "skel"
        self.assertTrue((project / "esphome" / "devices" / "skel.yaml").is_file())
        self.assertIn('label: "ZILLO\'S TEST"', (project / "esphome" / "devices" / "skel.yaml").read_text())
        self.assertEqual([p.name for p in (self.root / "projects").iterdir()], ["skel"])  # no staging folder left
        self.assertNotEqual(generate(self.root, "skel", "--size", "16x8").returncode, 0)

    def test_refused_names_and_titles(self):
        for args in (["class", "--size", "8x8"], ["skel", "--size", "8x8", "--title", 'a"b'],
                     ["skel", "--size", "8x8", "--title", "a\\b"]):
            self.assertNotEqual(generate(self.root, *args).returncode, 0, args)
        self.assertFalse((self.root / "projects").exists())

    def test_the_page_port_leaves_room_for_its_web_page(self):
        devices = self.root / "projects" / "other" / "esphome" / "devices"
        devices.mkdir(parents=True)
        (devices / "other.simulator.json").write_text(json.dumps({"port": 8771, "api_port": 6055}))
        ports = new_display.used_ports(self.root)
        self.assertEqual(ports["web_port"], [8781])
        self.assertEqual(new_display.free_page_port(ports), 8772)  # its web page, 8782, is free
        # Another display's web page on 8782 (set by hand): 8772 would collide with it through its own web page
        self.assertEqual(new_display.free_page_port({**ports, "web_port": [8781, 8782]}), 8773)

    @unittest.skipIf(compiler() is None, "no C++ compiler")
    def test_compiles_against_the_core(self):
        self.assertEqual(generate(self.root, "skel", "--size", "16x8").returncode, 0)
        # Side by side as ESPHome puts them: the core's components and the project's
        stage = self.root / "stage"
        stage.mkdir()
        for folder in (ROOT / "components").iterdir():
            if folder.is_dir():
                (stage / folder.name).symlink_to(folder, target_is_directory=True)
        components = self.root / "projects" / "skel" / "esphome" / "components"
        sources = []
        for folder in sorted(init.parent for init in components.rglob("__init__.py")):
            shutil.copytree(folder, stage / folder.name)
            sources += [p for p in (stage / folder.name).glob("*.cpp") if "_esphome." not in p.name]
            sources += (stage / folder.name).glob("tests/*.cpp")
        self.assertEqual(sorted(p.name for p in sources),
                         ["clock_view.cpp", "gradient.cpp", "gradient_test.cpp", "notification.cpp", "placeholder.cpp"])
        for source in sources:
            result = subprocess.run([compiler(), "-std=gnu++17", "-fsyntax-only", "-Wall", "-Wextra",
                                     "-Wno-unused-parameter", "-Werror", "-I", str(stage / "zilloscope"),
                                     "-I", str(ROOT / "tests"), str(source)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, f"{source.name}:\n{result.stderr[-3000:]}")


if __name__ == "__main__":
    unittest.main()

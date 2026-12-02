"""The tables written both in the Python of the core's ESPHome component and in its C++ (no ESPHome needed: the
files are read as text):

    python3 -m unittest discover -s tests/tools
"""
import ast
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CORE = ROOT / "components" / "zilloscope"
sys.path.insert(0, str(ROOT / "tools"))

from gen_config import settings_differences  # noqa: E402


def python_list(name):
    """A top-level list of strings of __init__.py."""
    tree = ast.parse((CORE / "__init__.py").read_text(encoding="utf-8"))
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(getattr(t, "id", None) == name for t in node.targets):
            return ast.literal_eval(node.value)
    raise AssertionError(f"{name} not in __init__.py")


def python_default(option):
    """The default of an option of the schema: cv.Optional(CONF_X, default=...)."""
    text = (CORE / "__init__.py").read_text(encoding="utf-8")
    match = re.search(rf"cv\.Optional\(CONF_{option.upper()}, default=([^)]+)\)", text)
    assert match, option
    return ast.literal_eval(match.group(1))


def cpp_strings(file, name):
    """The strings of a C++ array of const char *."""
    text = (CORE / file).read_text(encoding="utf-8")
    match = re.search(rf"{name}\[\]\s*=\s*\{{([^}}]*)\}}", text)
    assert match, name
    return re.findall(r'"([^"]*)"', match.group(1))


def cpp_default(field):
    """The default of a ControllerConfig field: name{value}."""
    text = (CORE / "types.h").read_text(encoding="utf-8")
    match = re.search(rf"\b{field}\{{([^}}]*)\}}", text)
    assert match, field
    return int(match.group(1), 0)


class Tables(unittest.TestCase):
    def test_slots(self):
        self.assertEqual(python_list("SLOTS"), cpp_strings("screen.cpp", "kSlotNames"))

    def test_notification_types(self):
        self.assertEqual(python_list("NOTIFICATION_TYPES"), cpp_strings("types.h", "kNotificationTypeNames"))

    def test_defaults(self):
        for option in ("seed", "waiting_min_ms"):
            self.assertEqual(python_default(option), cpp_default(option), option)

    def test_reserved_names(self):
        text = (CORE / "display_state.h").read_text(encoding="utf-8")
        cpp = [re.search(rf'{name}\[\] = "([^"]*)"', text).group(1) for name in ("kStreamMode", "kNoEffect")]
        self.assertEqual(list(python_list("RESERVED_NAMES")), cpp)

    def test_name_length(self):
        python = re.search(r'_NAME = re\.compile\(r"\^\[a-z0-9_\]\{1,(\d+)\}\$"\)',
                           (CORE / "__init__.py").read_text(encoding="utf-8"))
        cpp = re.search(r"kMaxItemName = (\d+);", (CORE / "display_state.h").read_text(encoding="utf-8"))
        self.assertEqual(python.group(1), cpp.group(1))


class WebChannel(unittest.TestCase):
    """components/zilloscope_web: the bound of an image message in __init__.py, from protocol.h and storage_feature.cpp."""

    WEB = ROOT / "components" / "zilloscope_web"

    def test_image_header(self):
        tree = ast.parse((self.WEB / "__init__.py").read_text(encoding="utf-8"))
        value = next(node.value for node in tree.body if isinstance(node, ast.Assign)
                     and any(getattr(t, "id", None) == "MAX_IMAGE_HEADER" for t in node.targets))
        python = eval(compile(ast.Expression(value), "MAX_IMAGE_HEADER", "eval"), {})  # a sum of literals
        header = re.search(r"kWebHeader = (\d+);", (self.WEB / "protocol.h").read_text(encoding="utf-8"))
        longest_id = re.search(r"id\.size\(\) > (\d+)", (self.WEB / "storage_feature.cpp").read_text(encoding="utf-8"))
        # header, then IMAGE's id: its length u8 and its bytes (CANVAS's size, 4 bytes, is shorter)
        self.assertEqual(python, int(header.group(1)) + 1 + int(longest_id.group(1)))

    def test_image_name(self):
        """The longest image name: the device's, the page's and the add-on gallery's."""
        device = re.search(r"kMaxName = (\d+);", (self.WEB / "storage_feature.h").read_text(encoding="utf-8"))
        page = re.search(r"export const MAX_NAME = (\d+);",
                         (ROOT / "web" / "embed" / "src" / "paint" / "stores.ts").read_text(encoding="utf-8"))
        gallery = re.search(r"const MAX_NAME: usize = (\d+);",
                            (ROOT / "addon" / "relay" / "src" / "gallery.rs").read_text(encoding="utf-8"))
        self.assertEqual(int(device.group(1)), int(page.group(1)))
        self.assertEqual(int(device.group(1)), int(gallery.group(1)))


class Settings(unittest.TestCase):
    """gen_config --check: the settings the device's main.cpp sets, against the simulator's."""

    MAIN = """
  zilloscope_zilloscope->set_size(35, 25);
  zilloscope_zilloscope->set_default_mode("time");
  zilloscope_zilloscope->set_splash(true);
  zilloscope_zilloscope->set_waiting_min_ms(3000);
  zilloscope_zilloscope->set_seed(1297763407);
  zilloscope_zilloscope->set_e131_universe(1);
  zilloscope_zilloscope->set_full_white_watts(158.0f);
  zilloscope_zilloscope->set_max_brightness(255);
"""
    SETTINGS = {"width": 35, "height": 25, "default_mode": "time", "splash": True, "waiting_min_ms": 3000,
                "seed": 0x4D5A4C4F, "e131_universe": 1, "full_white_watts": 158.0, "max_brightness": 255}

    def test_same(self):
        self.assertEqual(settings_differences(self.MAIN, self.SETTINGS), [])

    def test_different(self):
        self.assertEqual(settings_differences(self.MAIN, {**self.SETTINGS, "seed": 1, "height": 24}),
                         ["height: device 25, simulator 24", "seed: device 1297763407, simulator 1"])

    def test_missing(self):
        self.assertEqual(settings_differences(self.MAIN.replace("set_splash(true)", "x()"), self.SETTINGS),
                         ["set_splash: not called by the device"])


if __name__ == "__main__":
    unittest.main()

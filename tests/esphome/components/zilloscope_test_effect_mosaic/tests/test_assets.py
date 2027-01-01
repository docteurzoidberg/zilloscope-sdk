"""Unit tests of the mosaic effect's declaration (../__init__.py) and of its pack of assets, run by tools/run_tests.py
with ESPHome's Python."""
import importlib.util
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tests" / "registry"))

from component import load, registry  # noqa: E402

COMPONENT = Path(__file__).resolve().parents[1]
load(COMPONENT)


class Mosaic(unittest.TestCase):
    def setUp(self):
        self.mosaic = registry.get(registry.KIND_EFFECT, "mosaic")

    def test_its_pack_is_found_and_whole(self):
        self.assertEqual(self.mosaic.assets, COMPONENT / "mosaic.zsp")
        file, = registry.load_assets([self.mosaic, self.mosaic])
        self.assertEqual(file.name, "mosaic")

    def test_the_file_is_the_one_its_script_writes(self):
        spec = importlib.util.spec_from_file_location("make_mosaic_assets", COMPONENT / "art" / "make_assets.py")
        script = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(script)
        self.assertEqual(self.mosaic.assets.read_bytes(), script.pack())


if __name__ == "__main__":
    unittest.main()

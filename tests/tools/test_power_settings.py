"""The power estimate's settings a display's YAML copies from its light (components/zilloscope: power_gamma,
max_watts), against the light of its hardware YAML: a light changed alone would leave the simulator's estimate on the
old values without a word (REVIEW-PROJECTS PR3).

    python3 -m unittest discover -s tests/tools
"""
import importlib.util
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

from zstool.addon_options import load_yaml  # noqa: E402

# ESPHome's estimate of a light's current (power_estimation): 20 mA per channel at full white, 1 mA idle per LED
MA_PER_LED = 3 * 20 + 1


def lights(device_yaml: Path) -> list:
    """The lights of a hardware YAML that set a gamma or a current cap."""
    found = load_yaml(device_yaml).get("light") or []
    return [light for light in found if "gamma_correct" in light or "power_estimation" in light]


@unittest.skipUnless(importlib.util.find_spec("yaml"), "PyYAML (tools/requirements.txt)")
class PowerSettings(unittest.TestCase):
    def test_copied_from_the_light(self):
        checked = 0
        for shared in sorted(ROOT.glob("projects/*/esphome/devices/*.yaml")):
            core = load_yaml(shared).get("zilloscope") or {}
            if not core.get("full_white_watts"):
                continue
            project = shared.stem
            for hardware in sorted(shared.parent.glob(f"{project}-*.yaml")):
                for light in lights(hardware):
                    where = f"{hardware.relative_to(ROOT)}, light {light.get('name')}"
                    self.assertEqual(core.get("power_gamma", 1.0), light.get("gamma_correct", 2.8),
                                     f"{shared.name}: power_gamma, the gamma_correct of {where}")
                    cap = (light.get("power_estimation") or {}).get("max_current_ma")
                    if cap is None:
                        self.assertNotIn("max_watts", core, f"{shared.name}: max_watts without a cap in {where}")
                        continue
                    watts = core["full_white_watts"] * cap / (light["num_leds"] * MA_PER_LED)
                    self.assertLessEqual(abs(core.get("max_watts", 0) - watts), 1,
                                         f"{shared.name}: max_watts, {watts:.1f} W from the max_current_ma of {where}")
                    checked += 1
        self.assertGreater(checked, 0, "the Zillominee's light at least")


if __name__ == "__main__":
    unittest.main()

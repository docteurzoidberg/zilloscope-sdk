"""The warning about the display's sensors named otherwise than the card expects (components/zilloscope/__init__.py,
sensor_name_warnings), with ESPHome's Python, as test_registry.py."""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "components"))

import zilloscope  # noqa: E402


class SensorNames(unittest.TestCase):
    def test_slugs_as_home_assistant(self):
        self.assertEqual(zilloscope.entity_slug("Display state"), "display_state")
        self.assertEqual(zilloscope.entity_slug("État de l'affichage"), "etat_de_l_affichage")

    def test_the_names_the_card_expects(self):
        config = {"display_state_sensor": {"name": "Display state"},
                  "display_notification_sensor": {"name": "Display Notification"}}
        self.assertEqual(zilloscope.sensor_name_warnings(config), [])
        self.assertEqual(zilloscope.sensor_name_warnings({}), [], "no sensor: nothing to say")

    def test_other_names(self):
        config = {"display_state_sensor": {"name": "État de l'affichage"},
                  "display_notification_sensor": {"name": "Texte"}}
        warnings = zilloscope.sensor_name_warnings(config)
        self.assertEqual(len(warnings), 2)
        self.assertIn("ends in _etat_de_l_affichage, not _display_state", warnings[0])
        self.assertIn("option entity)", warnings[0])
        self.assertIn("option notification_entity)", warnings[1])


if __name__ == "__main__":
    unittest.main()

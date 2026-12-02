#!/usr/bin/env python3
"""Writes build/dashboards/megazillo.yaml: Megazillo's Home Assistant dashboard (the "Megazillo" dashboard,
lovelace-tests), laid out like the Zillominee's, with one view per entry of VIEWS: its simulator for now; the real
device's view (the same template with the megazillo_* entities and esphome.megazillo_* services) is to add once it
runs the firmware. The effects are read from esphome/devices/megazillo.yaml.

The labels are in the language of --lang, else of ZS_LANG (.env), else English; the layout and the translations are
in tools/zstool/dashboard.py, shared with the other projects.

Usage: dashboard.py [--json] [--lang en|fr] (YAML by default, JSON for lovelace/config/save)."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools"))
from zstool import dashboard  # noqa: E402

DEVICE_YAML = HERE.parent / "esphome" / "devices" / "megazillo.yaml"
SIMULATOR_JSON = HERE.parent / "esphome" / "devices" / "megazillo.simulator.json"
SIMULATOR = dashboard.simulator_pages(SIMULATOR_JSON)

# Each view: the card's device, the relay stream, the ESPHome service prefix, the entities, the display's web page.
VIEWS = [
    {
        "kind": "simulator",
        "device": "Megazillo Simulator",
        "stream": "megazillo_sim",
        "services": "megazillo_sim",
        "simulator": SIMULATOR,
        "web": dashboard.simulator_web_page(SIMULATOR_JSON),
        "display": "switch.megazillo_simulator_display",
        "brightness": "number.megazillo_simulator_brightness",
        "mode": "sensor.megazillo_simulator_current_display_mode",
        "effect": "sensor.megazillo_simulator_current_display_effect",
        "notification": "megazillo_simulator",
    },
]

# The mode buttons: (mode, label in tools/zstool/dashboard.py's LABELS, icon).
MODES = [("clock", "clock", "mdi:clock-outline"), ("weather", "weather", "mdi:weather-partly-cloudy"),
         ("effects", "effects", "mdi:auto-fix")]

EFFECT_ICONS = {
    "fire": "mdi:fire",
    "bubbles": "mdi:chart-bubble",
    "snow": "mdi:snowflake",
    "matrix": "mdi:matrix",
    "trees": "mdi:pine-tree",
    "aliens": "mdi:alien",
    "aurora": "mdi:weather-night",
    "warp": "mdi:rocket-launch",
    "sunset": "mdi:weather-sunset",
    "plasma": "mdi:blur",
    "fire_fine": "mdi:fire-circle",
    "fire_coarse": "mdi:campfire",
}


if __name__ == "__main__":
    dashboard.main("Megazillo", VIEWS, MODES, EFFECT_ICONS, DEVICE_YAML)

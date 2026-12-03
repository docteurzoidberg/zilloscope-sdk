"""Run by ESPHome's Python (tools/bench_effects.py): the environment of the ESP-IDF version ESPHome uses for its
ESP32 builds (the one it installed, ESP_IDF_FRAMEWORK_VERSION_LOOKUP["recommended"]), as JSON on stdout."""
import json
import os
import sys

from esphome.core import CORE
from esphome.components.esp32 import ESP_IDF_FRAMEWORK_VERSION_LOOKUP
from esphome.espidf import framework

version = str(ESP_IDF_FRAMEWORK_VERSION_LOOKUP["recommended"])
path = framework._get_framework_path(version)
python_env = framework._get_python_env_path(version)
if not path.is_dir() or not python_env.is_dir():
    raise SystemExit(f"ESP-IDF {version} is not installed: compile an ESP32 display once (esphome compile)")
CORE.build_path = sys.argv[1]  # the bench's build folder (ESPHome's ccache settings want one)
env = framework.get_framework_env(path, python_env, dict(os.environ))
print(json.dumps({"version": version, "env": env}))

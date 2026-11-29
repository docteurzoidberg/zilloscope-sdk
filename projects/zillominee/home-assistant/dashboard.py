#!/usr/bin/env python3
"""Writes build/dashboards/zillominee.yaml: the Zillominee's Home Assistant dashboard, laid out like Megazillo's, with one view for the
real device (first) and one for its simulator. Both views come from the same template; only the entities and the
ESPHome service prefix differ. The effects are read from esphome/devices/zillominee.yaml.

Usage: dashboard.py [--json] (YAML by default, JSON for lovelace/config/save)."""
import json
import sys
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
OUTPUT = HERE.parents[2] / "build" / "dashboards" / "zillominee.yaml"  # out of git: the addresses of .env
DEVICE_YAML = HERE.parent / "esphome" / "devices" / "zillominee.yaml"
sys.path.insert(0, str(HERE.parents[2] / "tools"))
from zstool.env import settings  # noqa: E402  (addresses of the installation: .env, see .env.example)

ENV = settings()
SIMULATOR_JSON = HERE.parent / "esphome" / "devices" / "zillominee.simulator.json"
PAGE_PORT = json.loads(SIMULATOR_JSON.read_text(encoding="utf-8"))["port"]
RELAY = f"ws://{ENV['ZS_HA_HOST']}:8771/ws/"  # the Zilloscope Cast add-on on Home Assistant
# The simulator's page on the PC (its test bench in the card): by the PC's address, and by localhost for the
# PC's own browser (it does not reach WSL by the PC's address)
SIMULATOR = [f"http://{ENV['ZS_PC_HOST']}:{PAGE_PORT}", f"http://localhost:{PAGE_PORT}"]

# Each view: the card's device, the relay stream, the ESPHome service prefix, the entities.
VIEWS = [
    {
        "title": "Zillominee",
        "path": "zillominee",
        "device": "Zillominee",
        "stream": "zillominee",
        "services": "zillominee",
        "display": "switch.zillominee_display",
        "brightness": "light.zillominee_matrix",  # the device's brightness is its light's
        "mode": "sensor.zillominee_mode",
        "effect": "sensor.zillominee_effect",
        "notification": "zillominee",
    },
    {
        "title": "Simulateur",
        "path": "simulateur",
        "device": "Zillominee Simulator",
        "stream": "zillominee_sim",
        "services": "zillominee_sim",
        "simulator": SIMULATOR,
        "display": "switch.zillominee_simulator_display",
        "brightness": "number.zillominee_simulator_brightness",
        "mode": "sensor.zillominee_simulator_mode",
        "effect": "sensor.zillominee_simulator_effect",
        "notification": "zillominee_simulator",
    },
]

MODES = [("time", "Heure", "mdi:clock-outline"), ("meteo", "Météo", "mdi:weather-partly-cloudy"),
         ("effects", "Effets", "mdi:auto-fix")]

EFFECT_ICONS = {
    "feu": "mdi:fire",
    "aquarium": "mdi:fishbowl-outline",
    "sapin": "mdi:pine-tree",
    "neige": "mdi:snowflake",
    "aliens": "mdi:alien",
    "aurora": "mdi:weather-night",
    "matrice": "mdi:matrix",
    "matrice_glyphes": "mdi:format-letter-matches",
    "matrice_origine": "mdi:history",
    "plasma": "mdi:blur",
    "plasma_arc_en_ciel": "mdi:looks",
    "plasma_lave": "mdi:lava-lamp",
    "plasma_neon": "mdi:lightbulb-fluorescent-tube-outline",
    "warp": "mdi:rocket-launch",
    "hyperespace": "mdi:star-shooting",
    "warp_tunnel": "mdi:tunnel",
    "warp_arc_en_ciel": "mdi:looks",
    "sunset": "mdi:weather-sunset",
    "sunset_coucher": "mdi:weather-sunset-down",
    "sunset_ville": "mdi:city",
    "sunset_mer": "mdi:waves",
}


def effect_names():
    config = yaml.safe_load(DEVICE_YAML.read_text(encoding="utf-8"))
    return [next(iter(item.values()))["name"] for item in config["zilloscope_effects"]]


def action(service, data=None):
    tap = {"action": "perform-action", "perform_action": service}
    if data:
        tap["data"] = data
    return tap


def button(name, icon, tap, columns, rows, show_name=True):
    card = {"type": "button", "icon": icon, "show_state": False, "tap_action": tap, "hold_action": {"action": "none"},
            "grid_options": {"columns": columns, "rows": rows}}
    if show_name:
        card["name"] = name
    else:
        card["show_name"] = False
    return card


def tile(entity, name, icon):
    return {"type": "tile", "entity": entity, "name": name, "icon": icon, "tap_action": {"action": "none"},
            "icon_tap_action": {"action": "none"}, "grid_options": {"columns": 8, "rows": 1}}


def view(v, effects):
    service = f"esphome.{v['services']}_"
    send = f"button.{v['notification']}_send_notification"
    if v["brightness"].startswith("light."):
        brightness = {"type": "tile", "entity": v["brightness"], "name": "Luminosité", "features_position": "inline",
                      "features": [{"type": "light-brightness"}], "grid_options": {"columns": "full"}}
        controls = [{"type": "entities", "entities": [{"entity": v["display"], "name": "Afficheur"}],
                     "show_header_toggle": False, "grid_options": {"columns": "full"}}, brightness]
    else:
        controls = [{"type": "entities", "show_header_toggle": False, "grid_options": {"columns": "full"},
                     "entities": [{"entity": v["display"], "name": "Afficheur"},
                                  {"entity": v["brightness"], "name": "Luminosité"}]}]
    return {
        "title": v["title"],
        "path": v["path"],
        "type": "sections",
        "max_columns": 3,
        "sections": [
            {"type": "grid", "column_span": 3, "cards": [
                {"type": "markdown", "content": " ", "text_only": True, "grid_options": {"columns": 9, "rows": 1}},
                {"type": "custom:zilloscope-card", "device": v["device"], "relay": RELAY + v["stream"],
                 **({"simulator": v["simulator"]} if "simulator" in v else {}),
                 "frame": False, "grid_options": {"columns": 18}},
            ]},
            {"type": "grid", "cards": [
                {"type": "heading", "heading": v["title"] if v["path"] == "zillominee" else "Zillominee (simulateur)",
                 "icon": "mdi:led-strip-variant"},
                *controls,
                {"type": "heading", "heading": "Notification", "icon": "mdi:message-text-outline"},
                {"type": "entities", "grid_options": {"columns": 9, "rows": 3}, "entities": [
                    {"entity": f"select.{v['notification']}_notification_type", "name": "Type"},
                    {"entity": f"text.{v['notification']}_notification_text", "name": "Texte"}]},
                {"type": "button", "entity": send, "name": "Envoyer", "icon": "mdi:send", "show_state": False,
                 "tap_action": {"action": "perform-action", "perform_action": "button.press",
                                "target": {"entity_id": send}},
                 "hold_action": {"action": "none"}, "grid_options": {"columns": 3, "rows": 3}},
            ]},
            {"type": "grid", "cards": [
                {"type": "heading", "heading": "Modes", "icon": "mdi:view-carousel"},
                tile(v["mode"], "Mode", "mdi:view-carousel"),
                button("", "mdi:skip-previous", action(service + "mode_prev"), 2, 1, show_name=False),
                button("", "mdi:skip-next", action(service + "mode_next"), 2, 1, show_name=False),
                *[button(label, icon, action(service + "mode", {"name": name}), 4, 2) for name, label, icon in MODES],
                {"type": "heading", "heading": "Stream E1.31", "icon": "mdi:play-network"},
                button("Démarrer", "mdi:play-network", action(service + "start_stream"), 6, 2),
                button("Arrêter", "mdi:stop-circle-outline", action(service + "stop_stream"), 6, 2),
            ]},
            {"type": "grid", "cards": [
                {"type": "heading", "heading": "Effets", "icon": "mdi:auto-fix"},
                tile(v["effect"], "Effet", "mdi:auto-fix"),
                button("", "mdi:skip-previous", action(service + "previous_effect"), 2, 1, show_name=False),
                button("", "mdi:skip-next", action(service + "next_effect"), 2, 1, show_name=False),
                *[button(name, EFFECT_ICONS.get(name, "mdi:auto-fix"), action(service + "start_effect", {"name": name}),
                         3, 2) for name in effects],
            ]},
        ],
    }


def dashboard():
    effects = effect_names()
    return {"title": "Zillominee", "views": [view(v, effects) for v in VIEWS]}


if __name__ == "__main__":
    config = dashboard()
    if "--json" in sys.argv:
        print(json.dumps(config, ensure_ascii=False))
    else:
        header = ("# Generated by dashboard.py: edit the script, not this file. Paste it in the raw configuration\n"
                  "# editor of the dashboard, or save it with lovelace/config/save.\n")
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_text(header + yaml.safe_dump(config, allow_unicode=True, sort_keys=False), encoding="utf-8",
                          newline="\n")
        print(OUTPUT.relative_to(HERE.parents[2]).as_posix())

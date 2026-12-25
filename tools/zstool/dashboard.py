"""The Home Assistant dashboards of the displays, in the user's language: what the projects' dashboard.py share.

A project's projects/<name>/home-assistant/dashboard.py gives its views (the real device, its simulator), its modes
and the icons of the effects of its YAML that have one of their own, then calls main(); the others have the icon of
their type, which its component declares (registry.register_effect(icon=)). The labels come from LABELS, in the language of --lang, else of the
ZS_LANG key (.env, see .env.example), else English. Only the labels are translated: the views' paths (their URLs),
the entities, the services and the effects' names stay as they are. The dashboard is written to
build/dashboards/<name>.yaml (out of git: it holds the addresses of .env), or printed as JSON with --json (for
lovelace/config/save)."""
import ast
import json
import sys
from pathlib import Path

from . import ROOT, addon_options, env

LANGUAGES = ("en", "fr")
LABELS = {
    "en": {
        "display": "Display", "brightness": "Brightness", "notification": "Notification", "type": "Type",
        "text": "Text", "send": "Send", "modes": "Modes", "mode": "Mode", "stream": "E1.31 stream", "start": "Start",
        "stop": "Stop", "effects": "Effects", "effect": "Effect", "simulator": "Simulator",
        "simulator_of": "{name} (simulator)", "clock": "Clock", "time": "Time", "weather": "Weather",
        "web_page": "Web page",
    },
    "fr": {
        "display": "Afficheur", "brightness": "Luminosité", "notification": "Notification", "type": "Type",
        "text": "Texte", "send": "Envoyer", "modes": "Modes", "mode": "Mode", "stream": "Stream E1.31",
        "start": "Démarrer", "stop": "Arrêter", "effects": "Effets", "effect": "Effet", "simulator": "Simulateur",
        "simulator_of": "{name} (simulateur)", "clock": "Horloge", "time": "Heure", "weather": "Météo",
        "web_page": "Page web",
    },
}
USAGE = "usage: dashboard.py [--json] [--lang en|fr]"


def parse(argv) -> tuple:
    """(--json given, the language of --lang or None); SystemExit on anything else."""
    as_json, lang, rest = False, None, list(argv)
    while rest:
        arg = rest.pop(0)
        if arg == "--json":
            as_json = True
        elif arg == "--lang" and rest:
            lang = rest.pop(0)
        else:
            raise SystemExit(USAGE)
    return as_json, lang


def language(chosen=None, root: Path = ROOT) -> str:
    """The language chosen, else ZS_LANG, else English; SystemExit for a language without labels."""
    chosen = (chosen or env.get("ZS_LANG", root=root) or "en").strip().lower()
    if chosen not in LANGUAGES:
        raise SystemExit(f"no dashboard labels in {chosen!r}: {', '.join(LANGUAGES)}")
    return chosen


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


# The entities a view shows, by key: their domain in Home Assistant and the option of the YAML's zilloscope: block that
# names them. A view may give one itself (the device's brightness: its light's).
ENTITIES = {
    "display": ("switch", "display_switch"),
    "brightness": ("number", "brightness_number"),
    "mode": ("sensor", "mode_sensor"),
    "effect": ("sensor", "effect_sensor"),
    "notification_type": ("select", "notification_type"),
    "notification_text": ("text", "notification_text"),
    "send": ("button", "notification_button"),
}


def object_id(text: str) -> str:
    """Home Assistant's slug of a name, as it makes an entity ID of a device's and an entity's names"""
    import re
    import unicodedata
    ascii_text = unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode()
    return re.sub(r"_+", "_", re.sub(r"[^a-z0-9]", "_", ascii_text.lower())).strip("_")


def entities(device_yaml: Path, device: str) -> dict:
    """The IDs of a view's entities, from the names the YAML gives them and the device's name: renamed in the YAML,
    renamed here (a hand-written ID would point at an entity that no longer exists)"""
    core = load_yaml(device_yaml).get("zilloscope") or {}
    out = {}
    for key, (domain, option) in ENTITIES.items():
        name = (core.get(option) or {}).get("name") if isinstance(core.get(option), dict) else None
        if name:
            out[key] = f"{domain}.{object_id(device)}_{object_id(name)}"
    return out


def load_yaml(path: Path) -> dict:
    """A YAML file of ESPHome, its tags (!include, !remove...) read as nothing"""
    import yaml

    class Loader(yaml.SafeLoader):
        pass

    Loader.add_multi_constructor("!", lambda loader, suffix, node: None)
    return yaml.load(path.read_text(encoding="utf-8"), Loader=Loader) or {}


def view(project, v, effects, modes, icons, relay, t, device_yaml: Path):
    """One view: v["kind"] is "device" (titled and headed by the project's name, path its name in lower case) or
    "simulator" (path "simulator"). v["web"], if any: the display's own web page (zilloscope_web), opened in a new
    tab by a row of the display's controls."""
    if v["kind"] == "device":
        title, path, heading = project, project.lower(), project
    else:
        title, path, heading = t["simulator"], "simulator", t["simulator_of"].format(name=project)
    service = f"esphome.{v['services']}_"
    e = {**entities(device_yaml, v["device"]), **{key: v[key] for key in ENTITIES if key in v}}
    send = e["send"]
    web = [web_row(v["web"], t)] if v.get("web") else []
    if e["brightness"].startswith("light."):
        brightness = {"type": "tile", "entity": e["brightness"], "name": t["brightness"],
                      "features_position": "inline", "features": [{"type": "light-brightness"}],
                      "grid_options": {"columns": "full"}}
        controls = [{"type": "entities", "entities": [{"entity": e["display"], "name": t["display"]}, *web],
                     "show_header_toggle": False, "grid_options": {"columns": "full"}}, brightness]
    else:
        controls = [{"type": "entities", "show_header_toggle": False, "grid_options": {"columns": "full"},
                     "entities": [{"entity": e["display"], "name": t["display"]},
                                  {"entity": e["brightness"], "name": t["brightness"]}, *web]}]
    return {
        "title": title,
        "path": path,
        "type": "sections",
        "max_columns": 3,
        "sections": [
            {"type": "grid", "column_span": 3, "cards": [
                {"type": "markdown", "content": " ", "text_only": True, "grid_options": {"columns": 9, "rows": 1}},
                {"type": "custom:zilloscope-card", "device": v["device"], "relay": relay + v["stream"],
                 **({"simulator": v["simulator"]} if "simulator" in v else {}),
                 "frame": False, "grid_options": {"columns": 18}},
            ]},
            {"type": "grid", "cards": [
                {"type": "heading", "heading": heading, "icon": "mdi:led-strip-variant"},
                *controls,
                {"type": "heading", "heading": t["notification"], "icon": "mdi:message-text-outline"},
                {"type": "entities", "grid_options": {"columns": 9, "rows": 3}, "entities": [
                    {"entity": e["notification_type"], "name": t["type"]},
                    {"entity": e["notification_text"], "name": t["text"]}]},
                {"type": "button", "entity": send, "name": t["send"], "icon": "mdi:send", "show_state": False,
                 "tap_action": {"action": "perform-action", "perform_action": "button.press",
                                "target": {"entity_id": send}},
                 "hold_action": {"action": "none"}, "grid_options": {"columns": 3, "rows": 3}},
            ]},
            {"type": "grid", "cards": [
                {"type": "heading", "heading": t["modes"], "icon": "mdi:view-carousel"},
                tile(e["mode"], t["mode"], "mdi:view-carousel"),
                button("", "mdi:skip-previous", action(service + "mode_prev"), 2, 1, show_name=False),
                button("", "mdi:skip-next", action(service + "mode_next"), 2, 1, show_name=False),
                *[button(t[label], icon, action(service + "mode", {"name": name}), 4, 2)
                  for name, label, icon in modes],
                {"type": "heading", "heading": t["stream"], "icon": "mdi:play-network"},
                button(t["start"], "mdi:play-network", action(service + "start_stream"), 6, 2),
                button(t["stop"], "mdi:stop-circle-outline", action(service + "stop_stream"), 6, 2),
            ]},
            {"type": "grid", "cards": [
                {"type": "heading", "heading": t["effects"], "icon": "mdi:auto-fix"},
                tile(e["effect"], t["effect"], "mdi:auto-fix"),
                button("", "mdi:skip-previous", action(service + "previous_effect"), 2, 1, show_name=False),
                button("", "mdi:skip-next", action(service + "next_effect"), 2, 1, show_name=False),
                *[button(name, icons.get(name, "mdi:auto-fix"), action(service + "start_effect", {"name": name}),
                         3, 2) for name in effects],
            ]},
        ],
    }


def web_row(url, t):
    """The row of the display's controls that opens its web page in a new tab."""
    return {"type": "weblink", "name": t["web_page"], "url": url, "icon": "mdi:web", "new_tab": True}


def effect_types(device_yaml: Path) -> dict:
    """{name: type} of the YAML's effects, in its order."""
    import yaml
    config = yaml.safe_load(device_yaml.read_text(encoding="utf-8"))
    return {options["name"]: kind for item in config["zilloscope_effects"] for kind, options in item.items()}


def type_icons(components: Path) -> dict:
    """{type: icon} of the effects that declare theirs: register_effect("<type>", ..., icon="mdi:...") in the __init__.py
    of the display's components, read without running them (they need ESPHome)."""
    icons = {}
    for init in sorted(components.glob("*/__init__.py")):
        for node in ast.walk(ast.parse(init.read_text(encoding="utf-8"))):
            if isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute) and node.func.attr == "register_effect":
                icon = next((ast.literal_eval(word.value) for word in node.keywords if word.arg == "icon"), None)
                if icon:
                    icons[ast.literal_eval(node.args[0])] = icon
    return icons


def effect_icons(device_yaml: Path, own: dict) -> dict:
    """{name: icon} of the YAML's effects: its own icon (`own`), else its type's; an effect without any is left out."""
    of_type = type_icons(device_yaml.parents[1] / "components")
    icons = {name: own.get(name) or of_type.get(kind) for name, kind in effect_types(device_yaml).items()}
    return {name: icon for name, icon in icons.items() if icon}


def dashboard(project, views, modes, icons, device_yaml: Path, lang: str, root: Path = ROOT) -> dict:
    """The whole dashboard of a project. modes: (mode name, label key of LABELS, icon) in the order of the buttons; icons:
    those of the YAML's effects that do not have their type's (effect_icons)."""
    # The Zilloscope Cast add-on on Home Assistant, on its ws_port
    relay = f"ws://{env.require('ZS_HA_HOST', root=root)}:{addon_options.relay_port(root)}/ws/"
    effects = list(effect_types(device_yaml))
    icons = effect_icons(device_yaml, icons)
    return {"title": project, "views": [view(project, v, effects, modes, icons, relay, LABELS[lang], device_yaml)
                                        for v in views]}


def simulator_pages(simulator_json: Path, root: Path = ROOT) -> list:
    """The simulator's page on the PC (its test bench in the card): by the PC's address, and by localhost for the PC's
    own browser (it does not reach WSL by the PC's address)."""
    port = json.loads(simulator_json.read_text(encoding="utf-8"))["port"]
    return [f"http://{env.require('ZS_PC_HOST', root=root)}:{port}", f"http://localhost:{port}"]


def device_page(hostname: str) -> str:
    """The web page of a real display: by its mDNS name (esphome: name: of its hardware YAML)."""
    return f"http://{hostname}.local/"


def simulator_web_page(simulator_json: Path, root: Path = ROOT) -> str:
    """The web page of a simulator (zilloscope_web): its web_port (default: its port + 10), by the PC's address."""
    settings = json.loads(simulator_json.read_text(encoding="utf-8"))
    port = settings.get("web_port", settings["port"] + 10)
    return f"http://{env.require('ZS_PC_HOST', root=root)}:{port}/"


def main(project, views, modes, icons, device_yaml: Path, argv=None) -> None:
    as_json, lang = parse(sys.argv[1:] if argv is None else argv)
    config = dashboard(project, views, modes, icons, device_yaml, language(lang))
    if as_json:
        print(json.dumps(config, ensure_ascii=False))
        return
    import yaml
    out = ROOT / "build" / "dashboards" / f"{project.lower()}.yaml"
    header = ("# Generated by dashboard.py: edit the script, not this file. Paste it in the raw configuration\n"
              "# editor of the dashboard, or save it with lovelace/config/save.\n")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(header + yaml.safe_dump(config, allow_unicode=True, sort_keys=False), encoding="utf-8",
                   newline="\n")
    print(out.relative_to(ROOT).as_posix())

"""The Zilloscope Cast add-on's display entries, as the displays' own files give them: the size and the E1.31 universe
of the shared YAML (zilloscope: width, height, e131_universe), the simulator's ports (<project>.simulator.json:
e131_port, web_port), the gallery the device's page names (zilloscope_web: gallery in its hardware YAML). Each project
has two entries: the device (<project>.local) and its simulator (on ZS_PC_HOST), named so that their slugs are
<project> and <project>_sim, the addresses the dashboards' cards open (relay ws://<ha>:8771/ws/<slug>).

entries() writes them for a new installation; differences() compares them with the add-on's options as Home Assistant
holds them: the values the add-on cannot check itself (the size, the device's universe, the simulator's ports, the
gallery), which nothing compared before (a universe copied wrong: the device ignores the relayed stream)."""
import json
import math
import urllib.parse
from pathlib import Path

from . import ROOT, env
from .displays import TESTBED, displays

E131_PORT = 5568
WS_PORT = 8771  # the relay's, the add-on's ws_port by default
CHANNELS = 510  # RGB channels of an E1.31 universe (170 lights)


def load_yaml(path: Path) -> dict:
    """A YAML file of ESPHome, its tags (!include, !remove, !secret...) read as nothing"""
    import yaml

    class Loader(yaml.SafeLoader):
        pass

    Loader.add_multi_constructor("!", lambda loader, suffix, node: None)
    return yaml.load(path.read_text(encoding="utf-8"), Loader=Loader) or {}


def project_settings(project: str, shared: Path) -> dict:
    """What the entries of a project come from"""
    core = load_yaml(shared).get("zilloscope") or {}
    folder = shared.parent
    simulator_json = folder / f"{project}.simulator.json"
    simulator = json.loads(simulator_json.read_text(encoding="utf-8")) if simulator_json.is_file() else {}
    gallery = None
    for hardware in sorted(folder.glob(f"{project}-*.yaml")):
        web = load_yaml(hardware).get("zilloscope_web") or {}
        gallery = web.get("gallery") or gallery
    port = int(simulator.get("port", 0))
    return {
        "width": int(core["width"]),
        "height": int(core["height"]),
        "e131_universe": int(core.get("e131_universe", 1)),
        "e131_port": int(simulator.get("e131_port", E131_PORT)),
        "web_port": int(simulator.get("web_port", port + 10 if port else 0)),
        "gallery": gallery,
    }


def universes(width: int, height: int) -> int:
    return math.ceil(width * height * 3 / CHANNELS)


def entries(projects: dict, pc_host: str) -> list:
    """The add-on's displays option for these projects ({name: shared YAML}): two entries each, the relay's input
    ranges one after the other, a hundred universes apart (more for a display that needs more)"""
    out, first = [], 1
    for project, shared in projects.items():
        s = project_settings(project, shared)
        title = project.capitalize()
        device = {"name": title, "target": f"{project}.local:{E131_PORT}", "width": s["width"], "height": s["height"],
                  "device_universe": s["e131_universe"]}
        if s["gallery"]:
            device["gallery"] = True
        simulator = {"name": f"{title} Sim", "target": f"{pc_host}:{s['e131_port']}", "width": s["width"],
                     "height": s["height"], "device_universe": s["e131_universe"]}
        if s["web_port"]:
            simulator["web"] = f"{pc_host}:{s['web_port']}"
        for entry in (device, simulator):
            entry["universe"] = first
            first += max(100, math.ceil(universes(s["width"], s["height"]) / 100) * 100)
            out.append(entry)
    return out


def slug(name: str) -> str:
    """The add-on's slug of a display name (addon/common/src/options.rs)"""
    out = ""
    for c in name.strip().lower():
        if c.isascii() and c.isalnum():
            out += c
        elif not out.endswith("_"):
            out += "_"
    return out.strip("_")


def relay_port(root: Path = ROOT) -> int:
    """The add-on's ws_port as this installation says it (ZS_RELAY_PORT of .env), WS_PORT by default."""
    value = (env.get("ZS_RELAY_PORT", root=root) or "").strip()
    if not value:
        return WS_PORT
    if not value.isdigit() or not 0 < int(value) < 65536:
        raise SystemExit(f"ZS_RELAY_PORT: {value} is not a port (the add-on's ws_port, 8771 by default)")
    return int(value)


def port_of(address: str, default: int) -> int:
    host, _, port = address.rpartition(":")
    return int(port) if host and port.isdigit() else default


def differences(options: dict, projects: dict, relay: int | None = None) -> list:
    """What the add-on's options say otherwise than the projects' files, as sentences; [] when they agree. An entry
    of no project is said too (missing() tells the projects' entries the add-on does not have). relay: the port the
    dashboards give the cards (relay_port), compared with ws_port."""
    problems = []
    ws_port = int(options.get("ws_port", WS_PORT))
    if relay is not None and relay != ws_port:
        problems.append(f"ws_port {ws_port}, the dashboards' relay on port {relay}: set ZS_RELAY_PORT={ws_port} in "
                        f".env and save the dashboards again")
    for entry in options.get("displays", []):
        name = entry.get("name", "?")
        key = slug(name)
        project = next((p for p in projects if key in (p, f"{p}_sim")), None)
        if project is None:
            problems.append(f"{name}: no project named {key} (its slug): not compared")
            continue
        s = project_settings(project, projects[project])
        simulator = key.endswith("_sim") and key != project
        said = []
        if (entry.get("width"), entry.get("height")) != (s["width"], s["height"]):
            said.append(f"{entry.get('width')} x {entry.get('height')}, the YAML's {s['width']} x {s['height']}")
        device_universe = entry.get("device_universe", entry.get("universe"))
        if device_universe != s["e131_universe"]:
            said.append(f"device_universe {device_universe}, the YAML's e131_universe {s['e131_universe']} (the "
                        f"display ignores the relayed stream)")
        if simulator:
            if port_of(entry.get("target", ""), E131_PORT) != s["e131_port"]:
                said.append(f"target {entry.get('target')}, the simulator's e131_port {s['e131_port']}")
            if s["web_port"] and port_of(entry.get("web", ""), 80) != s["web_port"]:
                said.append(f"web {entry.get('web')}, the simulator's web_port {s['web_port']}")
        else:
            wanted = bool(s["gallery"])
            if bool(entry.get("gallery")) != wanted:
                said.append(f"gallery {bool(entry.get('gallery'))}, the device's page "
                            + (f"names {s['gallery']}" if wanted else "names none"))
            if wanted:
                url = urllib.parse.urlsplit(s["gallery"])
                if url.port != ws_port or url.path.rstrip("/") != f"/gallery/{key}":
                    said.append(f"the device's gallery {s['gallery']}, the add-on's /gallery/{key} on port {ws_port}")
        problems += [f"{name}: {text}" for text in said]
    return problems


def missing(options: dict, projects: dict) -> list:
    """The slugs of the projects' entries (device, simulator) the add-on does not have: not an error, a display may
    go without its simulator"""
    have = {slug(entry.get("name", "")) for entry in options.get("displays", [])}
    return [key for project in projects for key in (project, f"{project}_sim") if key not in have]


def projects_named(names) -> dict:
    """The projects asked for (all but testbed when none), by name: their shared YAML"""
    known = {name: path for name, path in displays(ROOT).items() if name != TESTBED}
    unknown = [name for name in names if name not in known]
    if unknown:
        raise SystemExit(f"unknown project {', '.join(unknown)}: {', '.join(known)}")
    return {name: known[name] for name in names} if names else known


def pc_host() -> str:
    return env.require("ZS_PC_HOST")

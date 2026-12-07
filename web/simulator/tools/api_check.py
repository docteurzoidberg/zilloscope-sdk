#!/usr/bin/env python3
"""Checks the simulator's ESPHome native API with aioesphomeapi, the client library of Home Assistant.

Connects, reads the device info, lists entities and services, subscribes to states, optionally calls a service.
Usage: api_check.py [--host 127.0.0.1] [--port 6054] [--psk BASE64] [--set-key BASE64|""] [--call SERVICE key=value ...]
                    [--write-reference FILE | --reference FILE]
--set-key sets (or clears, with "") the encryption key, as Home Assistant does: connect with --psk of zeros first.
--write-reference writes the device's entities and services (platform, object_id, name and every option Home Assistant
gets; services with their arguments) as JSON; --reference compares them with such a file, and exits with 1 on a
difference. The reference lists of the simulators are in tests/api-reference/ (PLAN-EXTENSIONS: what Home Assistant
sees must not change).
"""
import argparse
import asyncio
import dataclasses
import enum
import json
from pathlib import Path
import sys

from aioesphomeapi import APIClient

# Fields that say nothing Home Assistant keeps: the sub-device (none here).
IGNORED_FIELDS = {"device_id"}


def plain(value):
    """An entity's or a service's field as JSON: enums by name, dataclasses and lists field by field."""
    if isinstance(value, enum.Enum):
        return value.name.lower()
    if dataclasses.is_dataclass(value):
        return {f.name: plain(getattr(value, f.name)) for f in dataclasses.fields(value) if f.name not in IGNORED_FIELDS}
    if isinstance(value, (list, tuple)):
        return [plain(item) for item in value]
    return value


def reference(info, entities, services):
    """What Home Assistant sees of the device, in a stable order."""
    listed = [{"platform": type(entity).__name__.removesuffix("Info"), **plain(entity)} for entity in entities]
    return {
        "device": info.name,
        "entities": sorted(listed, key=lambda e: (e["platform"], e["object_id"])),
        "services": sorted((plain(service) for service in services), key=lambda s: s["name"]),
    }


def differences(expected, actual):
    """Lines saying how `actual` differs from `expected` (two reference() results)."""
    lines = []
    if expected["device"] != actual["device"]:
        lines.append(f"device: {expected['device']!r} -> {actual['device']!r}")
    for part, name in (("entities", "object_id"), ("services", "name")):
        before = {item[name]: item for item in expected[part]}
        after = {item[name]: item for item in actual[part]}
        for key in sorted(before.keys() - after.keys()):
            lines.append(f"{part}: {key} missing")
        for key in sorted(after.keys() - before.keys()):
            lines.append(f"{part}: {key} added")
        for key in sorted(before.keys() & after.keys()):
            for field in sorted(set(before[key]) | set(after[key])):
                if before[key].get(field) != after[key].get(field):
                    lines.append(f"{part}: {key}.{field}: {before[key].get(field)!r} -> {after[key].get(field)!r}")
    return lines


async def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=6054)
    parser.add_argument("--psk", help="Noise pre-shared key, base64")
    parser.add_argument("--set-key", help="key to set on the device, base64; empty clears it")
    parser.add_argument("--call", nargs="+", metavar="ARG", help="SERVICE then key=value arguments")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--write-reference", type=Path, help="write the entities and services to this JSON file")
    group.add_argument("--reference", type=Path, help="compare the entities and services with this JSON file")
    options = parser.parse_args()

    client = APIClient(options.host, options.port, None, noise_psk=options.psk)
    await client.connect(login=True)
    if options.set_key is not None:
        ok = await client.noise_encryption_set_key(options.set_key.encode())
        print(f"set key: {'accepted' if ok else 'refused'}")
        await client.disconnect()
        return
    info = await client.device_info()
    print(f"device: {info.name} ({info.friendly_name}), mac {info.mac_address}, esphome {info.esphome_version}, "
          f"project {info.project_name} {info.project_version}")
    entities, services = await client.list_entities_services()
    if options.write_reference or options.reference:
        actual = reference(info, entities, services)
        await client.disconnect()
        if options.write_reference:
            options.write_reference.write_text(json.dumps(actual, indent=2, ensure_ascii=False) + "\n")
            print(f"{options.write_reference}: {len(actual['entities'])} entities, {len(actual['services'])} services")
            return
        lines = differences(json.loads(options.reference.read_text()), actual)
        for line in lines:
            print(line)
        print(f"{options.reference}: {'identical' if not lines else f'{len(lines)} difference(s)'}")
        sys.exit(1 if lines else 0)
    for entity in entities:
        print(f"entity: {type(entity).__name__} {entity.object_id} '{entity.name}' key={entity.key:08x}")
    for service in services:
        args = ", ".join(f"{a.name}:{a.type.name.lower()}" for a in service.args)
        print(f"service: {service.name}({args}) key={service.key:08x}")

    states = {}
    client.subscribe_states(lambda state: states.__setitem__(state.key, state))
    if options.call:
        name, *pairs = options.call
        service = next(s for s in services if s.name == name)
        values = dict(pair.split("=", 1) for pair in pairs)
        typed = {}
        for arg in service.args:
            raw = values.get(arg.name, "")
            typed[arg.name] = int(raw) if arg.type.name == "INT" else float(raw) if arg.type.name == "FLOAT" else raw
        await client.execute_service(service, typed)
        print(f"called: {name} {typed}")
    await asyncio.sleep(1.0)
    names = {e.key: e.object_id for e in entities}
    for key, state in states.items():
        print(f"state: {names.get(key, key)} = {getattr(state, 'state', state)}")
    await client.disconnect()


if __name__ == "__main__":
    asyncio.run(main())

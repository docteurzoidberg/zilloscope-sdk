#!/usr/bin/env python3
"""Checks the simulator's ESPHome native API with aioesphomeapi, the client library of Home Assistant.

Connects, reads the device info, lists entities and services, subscribes to states, optionally calls a service.
Usage: api_check.py [--host 127.0.0.1] [--port 6054] [--psk BASE64] [--set-key BASE64|""] [--call SERVICE key=value ...]
--set-key sets (or clears, with "") the encryption key, as Home Assistant does: connect with --psk of zeros first.
"""
import argparse
import asyncio

from aioesphomeapi import APIClient


async def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=6054)
    parser.add_argument("--psk", help="Noise pre-shared key, base64")
    parser.add_argument("--set-key", help="key to set on the device, base64; empty clears it")
    parser.add_argument("--call", nargs="+", metavar="ARG", help="SERVICE then key=value arguments")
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

#!/usr/bin/env python3
"""Simulators of the zilloscope displays: build, run in the background, stop, status, logs, tests.
  simulator.py list | status | all stop
  simulator.py <project> [sim|web] build
  simulator.py <project> run [--watch] [--mdns|--no-mdns] | stop | restart | status | logs [n]
  simulator.py <project> test [config|native|mirror|files|all] [seconds]
sim = the simulated device (<project>_sim), web = the mirror (<project>_web); one server runs the device and
serves the page with the mirror, so run, stop and status take no part.
Instances run detached (they outlive the Claude session): pid and log in web/simulator/.state/<project>/; with
ZS_TOOLCHAIN=docker, a container zs-sim-<project> of the toolchain's image.
Full build and test logs in the tools' cache (zstool.locate.cache_dir); only the useful lines are shown."""
import json
import math
import os
import re
import sys
import time
from pathlib import Path

import zstool
from zstool import ROOT, env, process, toolchain
from zstool.displays import displays
from zstool.locate import cache_dir, esphome_python
from zstool.run import logged
from zstool.websocket import WebSocket

PARTS = ("sim", "web")
ACTIONS = "build, run, stop, restart, status, logs, test"
DEFAULTS = {"port": 8770, "api_port": 6054, "e131_port": 5568, "mdns": False}
CACHE = cache_dir()


def die(message: str):
    raise SystemExit(message)


# The ports the server takes from its environment first (web/simulator/server/main.ts), over the JSON.
PORT_VARIABLES = {"port": "ZS_PORT", "api_port": "ZS_API_PORT", "web_port": "ZS_WEB_PORT", "e131_port": "ZS_E131_PORT"}


def settings(project: str, environment=None) -> dict:
    """<project>.simulator.json, next to its YAML, over the defaults, and under the ZS_*PORT variables, as the server
    reads them."""
    environment = os.environ if environment is None else environment
    file = displays()[project].parent / f"{project}.simulator.json"
    values = {**DEFAULTS, **(json.loads(file.read_text(encoding="utf-8")) if file.is_file() else {})}
    for key, variable in PORT_VARIABLES.items():
        if environment.get(variable, "").strip():
            try:
                values[key] = int(environment[variable])
            except ValueError:
                die(f"{variable}={environment[variable]}: not a port")
    # The display's own web page (zilloscope_web, when its YAML has it), as web/simulator/server/main.ts
    values.setdefault("web_port", values["port"] + 10)
    return values


def state_dir(project: str) -> Path:
    return ROOT / "web" / "simulator" / ".state" / project


def instance(project: str):
    """The project's instance: the kind its state file says (it may have been started in the other mode), else
    the kind of the current mode."""
    folder = state_dir(project)
    if (folder / "server.container").is_file():
        return process.Container(folder, f"zs-sim-{project}")
    if (folder / "server.pid").is_file() or not toolchain.elsewhere():
        return process.Local(folder)
    return process.Container(folder, f"zs-sim-{project}")


def running(project: str) -> str | None:
    """How to name the project's instance while it runs ("pid 123", "container zs-sim-testbed"), else None."""
    return instance(project).running()


def page_origins() -> str:
    """The origins whose pages may drive a simulator through its WebSocket /ws, besides its own page (ZS_SIM_ORIGINS
    of the server, web/simulator/server/access.ts): Home Assistant's (ZS_HA_HOST, port 8123), where the card has its
    test bench (and ZS_HA_URL's), and those of ZS_SIM_ORIGINS in .env."""
    host = env.get("ZS_HA_HOST")
    listed = [f"{scheme}://{host}:8123" for scheme in ("http", "https")] if host else []
    url = env.get("ZS_HA_URL")
    if url and url.rstrip("/") not in listed:
        listed.append(url.rstrip("/"))
    listed += [origin.strip() for origin in (env.get("ZS_SIM_ORIGINS") or "").split(",") if origin.strip()]
    return ",".join(listed)


def ports_free(values: dict):
    """Done once the ports are free (a server may outlive its watcher for a moment)."""
    return lambda: not any(process.tcp_listening(values[key]) for key in ("port", "api_port", "web_port"))


def npx() -> str:
    return toolchain.tool("npx")


def page_status(port: int, timeout: float = 3.0) -> dict:
    """The status message of a running instance's page WebSocket; {} when it does not answer within timeout."""
    deadline = time.monotonic() + timeout
    try:
        socket = WebSocket(f"ws://127.0.0.1:{port}/ws", timeout=timeout)
    except OSError:
        return {}
    try:
        while (left := deadline - time.monotonic()) > 0:
            socket.sock.settimeout(left)
            message = socket.receive()
            if message.get("t") == "status":
                return message.get("status") or {}
    except (OSError, ValueError):
        return {}
    finally:
        socket.close()
    return {}


def built(path: Path) -> str:
    return time.strftime("%d/%m %H:%M", time.localtime(path.stat().st_mtime))


def kilobytes(path: Path) -> int:
    """As du -k: the disk blocks used, in KB (the size rounded up on Windows)."""
    stat = path.stat()
    blocks = getattr(stat, "st_blocks", None)
    return math.ceil(blocks * 512 / 1024) if blocks is not None else math.ceil(stat.st_size / 1024)


def port_taken_message(port: int) -> str | None:
    if not process.tcp_listening(port):
        return None
    pid = process.tcp_owner(port)
    if pid is None:
        return f"port {port} taken by another program"
    line = process.command_line(pid)
    return f"port {port} taken by pid {pid}" + (f" ({line})" if line else "")


# ---- actions


def build(project: str, parts) -> None:
    log = CACHE / f"{project}.build.log"
    if logged([sys.executable, ROOT / "tools" / "build_wasm.py", project, *parts], log):
        for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith("check:") or "fingerprint" in line:
                print(line)
        for part in PARTS:
            file = ROOT / "build" / "wasm" / f"{project}_{part}.mjs"
            if file.is_file():
                print(f"{part}: build/wasm/{project}_{part}.mjs ({kilobytes(file)} KB, "
                      f"{time.strftime('%H:%M:%S', time.localtime(file.stat().st_mtime))})")
        print(f"OK (log: {log})")
        return
    useful = re.compile(r"error|Error|check:|^\[.*\]|FAIL|unknown display")
    lines = [line for line in log.read_text(encoding="utf-8", errors="replace").splitlines()
             if useful.search(line) and not re.match(r"^\[\d+/\d+\] Building", line)]
    print("\n".join(lines[-25:]))
    die(f"FAILED (log: {log})")


def run(project: str, options) -> None:
    watch, mdns = False, None
    for option in options:
        if option == "--watch":
            watch = True
        elif option == "--mdns":
            mdns = True
        elif option == "--no-mdns":
            mdns = False
        else:
            die(f"unknown option: {option}")
    if not (ROOT / "build" / "wasm" / f"{project}_sim.mjs").is_file():
        die(f"{project} is not built: simulator.py {project} build")
    label = running(project)
    if label:
        die(f"{project} already runs ({label}): simulator.py {project} restart")
    instance(project).forget()  # a stopped instance's state, of either kind
    values = settings(project)
    port, api, e131, web = values["port"], values["api_port"], values["e131_port"], values["web_port"]
    taken, other = process.udp_taken(e131)
    if taken:
        die(f"E1.31 port {e131} taken{f' by pid {other}' if other else ''}: give each simulator its own e131_port")
    for p in (port, api, web):
        message = port_taken_message(p)
        if message:
            die(message)
    if mdns is None and os.environ.get("ZS_MDNS"):
        mdns = os.environ["ZS_MDNS"] != "0"
    container = toolchain.elsewhere()
    host_network = container and toolchain.host_network()
    note = ""
    if container and not host_network and mdns is not False and (mdns or values["mdns"]):
        if mdns:  # asked for: say why not
            die("mDNS needs Docker's host network, which Docker Desktop has not: --no-mdns"
                + ("" if toolchain.DOCKER_ONLY else ", or ZS_TOOLCHAIN=local"))
        note = " (Docker Desktop)"
    if mdns is None:
        mdns = bool(values["mdns"]) and not note

    runner = [npx(), "tsx", "simulator/server/main.ts"]
    if watch:
        runner = [npx(), "tsx", "watch", "--clear-screen=false", "--include",
                  f"../build/wasm/{project}_sim.wasm", "simulator/server/main.ts"]
    environment = {**os.environ, "ZS_PROJECT": project, "ZS_MDNS": "1" if mdns else "0",
                   "ZS_SIM_ORIGINS": page_origins()}
    if container:
        # Ready once the page answers: Docker accepts on published ports before the server listens.
        server = process.Container(state_dir(project), f"zs-sim-{project}")
        server.start(toolchain.image_command(
            runner, ROOT / "web", environment, detach=True, name=server.name,
            labels=(f"zilloscope.project={project}",), network="host" if host_network else None,
            ports=() if host_network else (f"{port}:{port}", f"{api}:{api}", f"{web}:{web}", f"{e131}:{e131}/udp")),
            environment)
        ready, tries = (lambda: bool(page_status(port, 1.0))), 120
    else:
        server = process.Local(state_dir(project))
        server.start(runner, ROOT / "web", environment)
        ready, tries = (lambda: process.tcp_listening(port) and process.tcp_listening(api)), 40
    for _ in range(tries):
        if ready():
            break
        if server.running() is None:
            print(server.tail(20))
            server.forget()
            die(f"{project} stopped at start")
        time.sleep(0.5)
    else:
        print(server.tail(20))
        server.stop(done=ports_free(values))  # not left running: the next run would say it already runs
        die(f"{project} does not answer on port {port} (stopped)")
    print(f"{project}: http://localhost:{port}/  API {api}  mDNS {f'on ({project}-sim)' if mdns else 'off'}{note}"
          f"{'  (watch)' if watch else ''}  {server.running()}")


def stop(project: str) -> None:
    server = instance(project)
    if server.running() is None:
        print(f"{project}: not running")
        server.forget()
        return
    server.stop(done=ports_free(settings(project)))
    print(f"{project}: stopped")


def status(project: str) -> None:
    values = settings(project)
    port, api = values["port"], values["api_port"]
    server = instance(project)
    label = server.running()
    if label is None:
        message = port_taken_message(port)
        print(f"{project}: not running" + (f" ({message}, not started by simulator.py)" if message else ""))
        return
    state = page_status(port)
    line = f"{project}: {label}, up {server.uptime()}, http://localhost:{port}/, API {api}"
    if state:
        ha = ("HA connected" + (" (encrypted)" if state.get("api_encrypted") else "")) if state.get("api_clients") \
            else "HA offline"
        line += f"\n  {state['state']}, mode {state['mode'] or '-'}, effect {state['effect']}, {state['fps']} fps, {ha}"
    else:
        line += "\n  (no status: the page WebSocket did not answer)"
    print(line)


def test(project: str, args) -> None:
    what = args[0] if args else "all"
    seconds = args[1] if len(args) > 1 else "60"
    if what not in ("config", "native", "mirror", "files", "all"):
        die(f"unknown test: {what} (config, native, mirror, files, all)")
    failed = False

    def check(name, command, keep, show_on_failure, **options):
        nonlocal failed
        log = CACHE / name
        ok = logged(command, log, **options)
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
        if ok:
            print("\n".join(line for line in lines if re.search(keep, line)))
        else:
            print("\n".join(show_on_failure(lines)))
            failed = True

    if what in ("config", "all"):
        check(f"{project}.config.log", [esphome_python() or sys.executable, ROOT / "tools" / "gen_config.py",
                                        "--check", displays()[project]],
              r"^check:", lambda lines: lines[-20:])
    if what in ("native", "all"):
        check("native.log", [sys.executable, ROOT / "tools" / "run_tests.py"], r"failure",
              lambda lines: [line for line in lines if re.search(r"FAIL|error|failure", line)][-20:])
    if what in ("mirror", "all"):
        environment = {**os.environ, "ZS_PROJECT": project}
        mirror = toolchain.command([npx(), "tsx", "simulator/test/mirror-replay.ts", seconds], ROOT / "web",
                                   environment)
        check(f"{project}.mirror.log", mirror, r"differ|each", lambda lines: lines[-20:], cwd=ROOT / "web",
              env=environment)
    if what in ("files", "all"):  # the memory card's, over HTTP
        environment = {**os.environ, "ZS_PROJECT": project}
        files = toolchain.command([npx(), "tsx", "simulator/test/card-files.ts"], ROOT / "web", environment)
        check(f"{project}.files.log", files, r"card's files", lambda lines: [line[:300] for line in lines[-20:]],
              cwd=ROOT / "web", env=environment)
    if failed:
        die(f"FAILED (logs in {CACHE})")
    print("OK")


def list_displays() -> None:
    row = "{:<12} {:<6} {:<6} {:<6} {:<6} {:<5} {:<12} {}"
    print(row.format("display", "page", "api", "e131", "web", "mdns", "built", "running"))
    for project in displays():
        values = settings(project)
        module = ROOT / "build" / "wasm" / f"{project}_sim.mjs"
        print(row.format(project, values["port"], values["api_port"], values["e131_port"], values["web_port"],
                         str(values["mdns"]).lower(), built(module) if module.is_file() else "no",
                         running(project) or "-"))


def main(argv) -> None:
    zstool.start(sys.argv, host=True)
    CACHE.mkdir(parents=True, exist_ok=True)
    if not argv:
        print("\n".join(__doc__.splitlines()[:9]))
        sys.exit(1)
    known = displays()
    if argv[0] == "list":
        list_displays()
        return
    if argv[0] == "status":
        for project in known:
            if running(project):
                status(project)
        return
    if argv[0] == "all":
        if argv[1:] != ["stop"]:
            die("simulator.py all stop")
        for project in known:
            if running(project):
                stop(project)
        return

    project, rest = argv[0], argv[1:]
    if project not in known:
        die(f"unknown display: {project} (known: {' '.join(known)})")
    part = []
    if rest and rest[0] in PARTS:
        part, rest = [rest[0]], rest[1:]
    action, rest = (rest[0], rest[1:]) if rest else ("status", [])
    if part and action != "build":
        die(f"{action} takes no part: one server runs the device ({project}-sim) and serves the page with the mirror")
    if action == "build":
        build(project, part)
    elif action == "run":
        run(project, rest)
    elif action == "stop":
        stop(project)
    elif action == "restart":
        server = instance(project)
        if server.running():
            server.stop(done=ports_free(settings(project)))
        server.forget()
        run(project, rest)
    elif action == "status":
        status(project)
    elif action == "logs":
        if rest and not rest[0].isdigit():
            die(f"logs {rest[0]}: a number of lines")
        print(instance(project).tail(int(rest[0]) if rest else 30))
    elif action == "test":
        test(project, rest)
    else:
        die(f"unknown action: {action} ({ACTIONS})")


if __name__ == "__main__":
    main(sys.argv[1:])

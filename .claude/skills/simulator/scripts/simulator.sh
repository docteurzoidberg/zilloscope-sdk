#!/bin/bash
# Simulators of the zilloscope displays: build, run in the background, stop, status, logs, tests.
#   simulator.sh list | status | all stop
#   simulator.sh <project> [sim|web] build
#   simulator.sh <project> run [--watch] [--mdns|--no-mdns] | stop | restart | status | logs [n]
#   simulator.sh <project> test [config|native|mirror|all] [seconds]
# sim = the simulated device (<project>_sim), web = the mirror (<project>_web); one server runs the device and
# serves the page with the mirror, so run, stop and status take no part.
# Instances run detached (they outlive the Claude session): pid and log in web/simulator/.state/<project>/.
# Full build and test logs in ~/.cache/zilloscope-sim/; only the useful lines are shown.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
SCRIPTS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CACHE="$HOME/.cache/zilloscope-sim"
ESPHOME_PYTHON="${ESPHOME_PYTHON:-$HOME/esphome/venv/bin/python}"
mkdir -p "$CACHE"

die() { echo "$*" >&2; exit 1; }

# The shared YAML of a display: projects/<p>/esphome/devices/<p>.yaml, or the core's testbed.
yaml_of() {
  if [ "$1" = testbed ]; then echo "$ROOT/tests/esphome/devices/testbed.yaml"; return; fi
  local yaml="$ROOT/projects/$1/esphome/devices/$1.yaml"
  [ -f "$yaml" ] && echo "$yaml"
}

displays() {
  for yaml in "$ROOT"/projects/*/esphome/devices/*.yaml; do
    local p; p="$(basename "$yaml" .yaml)"
    [ "$yaml" = "$ROOT/projects/$p/esphome/devices/$p.yaml" ] && echo "$p"
  done
  echo testbed
}

# A setting of <project>.simulator.json, or the default.
setting() {
  local file; file="$(dirname "$(yaml_of "$1")")/$1.simulator.json"
  python3 -c 'import json,sys; d=json.load(open(sys.argv[1])) if __import__("os").path.exists(sys.argv[1]) else {}; v=d.get(sys.argv[2], sys.argv[3]); print(str(v).lower() if isinstance(v,bool) else v)' "$file" "$2" "$3"
}

state_dir() { echo "$ROOT/web/simulator/.state/$1"; }
pid_of() {
  local file; file="$(state_dir "$1")/server.pid"
  [ -f "$file" ] || return 1
  local pid; pid="$(cat "$file")"
  kill -0 "$pid" 2>/dev/null && echo "$pid"
}
listener() { ss -ltnpH "sport = :$1" 2>/dev/null | grep -o 'pid=[0-9]*' | head -1 | cut -d= -f2; }

cmd_build() {
  local project="$1"; shift
  local log="$CACHE/$project.build.log"
  if "$ROOT/tools/build-wasm.sh" "$project" "$@" >"$log" 2>&1; then
    grep -E "^check:|fingerprint" "$log"
    for part in sim web; do
      local f="$ROOT/build/wasm/${project}_$part.mjs"
      [ -f "$f" ] && echo "$part: build/wasm/${project}_$part.mjs ($(du -k "$f" | cut -f1) KB, $(date -r "$f" +%H:%M:%S))"
    done
    echo "OK (log: $log)"
  else
    grep -E "error|Error|check:|^\[.*\]|FAIL|unknown display" "$log" | grep -v "^\[[0-9]*/[0-9]*\] Building" | tail -25
    die "FAILED (log: $log)"
  fi
}

cmd_run() {
  local project="$1"; shift
  local watch=0 mdns=""
  for a in "$@"; do
    case "$a" in
      --watch) watch=1 ;;
      --mdns) mdns=1 ;;
      --no-mdns) mdns=0 ;;
      *) die "unknown option: $a" ;;
    esac
  done
  [ -f "$ROOT/build/wasm/${project}_sim.mjs" ] || die "$project is not built: simulator.sh $project build"
  local pid; pid="$(pid_of "$project")" && die "$project already runs (pid $pid): simulator.sh $project restart"
  local port api; port="$(setting "$project" port 8770)"; api="$(setting "$project" api_port 6054)"
  local e131; e131="$(setting "$project" e131_port 5568)"
  local taken; taken="$(ss -lunpH "sport = :$e131" | grep -o 'pid=[0-9]*' | head -1 | cut -d= -f2)"
  [ -n "$taken" ] && die "E1.31 port $e131 taken by pid $taken: give each simulator its own e131_port"
  for p in "$port" "$api"; do
    local other; other="$(listener "$p")"
    [ -n "$other" ] && die "port $p taken by pid $other ($(ps -o args= -p "$other" | cut -c1-80))"
  done
  [ -n "$mdns" ] || mdns="$( [ "$(setting "$project" mdns false)" = true ] && echo 1 || echo 0)"
  local dir; dir="$(state_dir "$project")"; mkdir -p "$dir"
  rm -f "$dir/server.pid"
  local runner=(npx tsx simulator/server/main.ts)
  [ "$watch" = 1 ] && runner=(npx tsx watch --clear-screen=false --include "../build/wasm/${project}_sim.wasm" simulator/server/main.ts)
  # A new session whose leader writes its own pid: stop kills the whole group (npx, tsx watch, the server).
  (cd "$ROOT/web" && ZS_PROJECT="$project" ZS_MDNS="$mdns" setsid bash -c 'echo $$ >"$0"; exec "$@"' \
    "$dir/server.pid" "${runner[@]}" </dev/null >"$dir/server.log" 2>&1 &)
  for _ in $(seq 1 20); do [ -s "$dir/server.pid" ] && break; sleep 0.1; done
  for _ in $(seq 1 40); do
    [ -n "$(listener "$port")" ] && [ -n "$(listener "$api")" ] && break
    pid_of "$project" >/dev/null || { tail -20 "$dir/server.log"; die "$project stopped at start"; }
    sleep 0.5
  done
  [ -n "$(listener "$port")" ] || { tail -20 "$dir/server.log"; die "$project does not answer on port $port"; }
  echo "$project: http://localhost:$port/  API $api  mDNS $([ "$mdns" = 1 ] && echo "on ($project-sim)" || echo off)$([ "$watch" = 1 ] && echo "  (watch)")  pid $(pid_of "$project")"
}

cmd_stop() {
  local project="$1" pid
  pid="$(pid_of "$project")" || { echo "$project: not running"; rm -f "$(state_dir "$project")/server.pid"; return 0; }
  local port api; port="$(setting "$project" port 8770)"; api="$(setting "$project" api_port 6054)"
  kill -TERM -- "-$pid" 2>/dev/null || kill -TERM "$pid"
  # Done once the group is gone and the ports are free (the server may outlive its watcher for a moment).
  for _ in $(seq 1 40); do
    pgrep -g "$pid" >/dev/null || { [ -z "$(listener "$port")" ] && [ -z "$(listener "$api")" ] && break; }
    sleep 0.25
  done
  pgrep -g "$pid" >/dev/null && kill -KILL -- "-$pid" 2>/dev/null
  rm -f "$(state_dir "$project")/server.pid"
  echo "$project: stopped"
}

cmd_status() {
  local project="$1" pid port api
  port="$(setting "$project" port 8770)"; api="$(setting "$project" api_port 6054)"
  if ! pid="$(pid_of "$project")"; then
    local other; other="$(listener "$port")"
    echo "$project: not running$([ -n "$other" ] && echo " (port $port taken by pid $other, not started by simulator.sh)")"
    return
  fi
  local since; since="$(ps -o etime= -p "$pid" | tr -d ' ')"
  local status; status="$(node "$SCRIPTS/status.mjs" "$port" "$ROOT" 2>/dev/null)"
  python3 - "$project" "$pid" "$since" "$port" "$api" "$status" <<'PY'
import json, sys
project, pid, since, port, api, status = sys.argv[1:]
s = json.loads(status or "{}")
line = f"{project}: pid {pid}, up {since}, http://localhost:{port}/, API {api}"
if s:
    ha = "HA connected" + (" (encrypted)" if s.get("api_encrypted") else "") if s.get("api_clients") else "HA offline"
    line += f"\n  {s['state']}, mode {s['mode'] or '-'}, effect {s['effect']}, {s['fps']} fps, {ha}"
else:
    line += "\n  (no status: the page WebSocket did not answer)"
print(line)
PY
}

cmd_test() {
  local project="$1" what="${2:-all}" seconds="${3:-60}" failed=0
  local yaml; yaml="$(yaml_of "$project")"
  if [ "$what" = config ] || [ "$what" = all ]; then
    "$ESPHOME_PYTHON" "$ROOT/tools/gen_config.py" --check "$yaml" >"$CACHE/$project.config.log" 2>&1 \
      && grep -E "^check:" "$CACHE/$project.config.log" \
      || { tail -20 "$CACHE/$project.config.log"; failed=1; }
  fi
  if [ "$what" = native ] || [ "$what" = all ]; then
    "$ROOT/tools/run-tests.sh" >"$CACHE/native.log" 2>&1 \
      && grep -E "failure" "$CACHE/native.log" \
      || { grep -E "FAIL|error|failure" "$CACHE/native.log" | tail -20; failed=1; }
  fi
  if [ "$what" = mirror ] || [ "$what" = all ]; then
    (cd "$ROOT/web" && ZS_PROJECT="$project" npx tsx simulator/test/mirror-replay.ts "$seconds") >"$CACHE/$project.mirror.log" 2>&1 \
      && grep -E "differ|each" "$CACHE/$project.mirror.log" \
      || { tail -20 "$CACHE/$project.mirror.log"; failed=1; }
  fi
  [ "$failed" = 0 ] && echo "OK" || die "FAILED (logs in $CACHE)"
}

cmd_list() {
  printf '%-12s %-6s %-6s %-6s %-5s %-12s %s\n' display page api e131 mdns built running
  for p in $(displays); do
    local built=no running=-
    [ -f "$ROOT/build/wasm/${p}_sim.mjs" ] && built="$(date -r "$ROOT/build/wasm/${p}_sim.mjs" '+%d/%m %H:%M')"
    pid_of "$p" >/dev/null && running="pid $(pid_of "$p")"
    printf '%-12s %-6s %-6s %-6s %-5s %-12s %s\n' "$p" "$(setting "$p" port 8770)" "$(setting "$p" api_port 6054)" \
      "$(setting "$p" e131_port 5568)" "$(setting "$p" mdns false)" "$built" "$running"
  done
}

[ $# -ge 1 ] || { sed -n 2,9p "${BASH_SOURCE[0]}" | sed 's/^# //'; exit 1; }
case "$1" in
  list) cmd_list; exit ;;
  status) for p in $(displays); do pid_of "$p" >/dev/null && cmd_status "$p"; done; exit ;;
  all)
    [ "${2:-}" = stop ] || die "simulator.sh all stop"
    for p in $(displays); do pid_of "$p" >/dev/null && cmd_stop "$p"; done; exit ;;
esac

project="$1"; shift
[ -n "$(yaml_of "$project")" ] || die "unknown display: $project (known: $(displays | tr '\n' ' '))"
part=""
case "${1:-}" in sim|web) part="$1"; shift ;; esac
action="${1:-status}"; [ $# -gt 0 ] && shift
[ -z "$part" ] || [ "$action" = build ] \
  || die "$action takes no part: one server runs the device ($project-sim) and serves the page with the mirror"
case "$action" in
  build) cmd_build "$project" $part ;;
  run) cmd_run "$project" "$@" ;;
  stop) cmd_stop "$project" ;;
  restart) cmd_stop "$project" >/dev/null; cmd_run "$project" "$@" ;;
  status) cmd_status "$project" ;;
  logs) tail -n "${1:-30}" "$(state_dir "$project")/server.log" ;;
  test) cmd_test "$project" "$@" ;;
  *) die "unknown action: $action (build, run, stop, restart, status, logs, test)" ;;
esac

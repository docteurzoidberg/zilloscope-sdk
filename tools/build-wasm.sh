#!/bin/bash
# Builds to WebAssembly in build/wasm/, for every display or the ones named (tools/build-wasm.sh zillominee [sim|web]):
# its configuration first (tools/gen_config.py --check, validated by ESPHome, in build/generated/<project>/), then its
# simulated device (<project>_sim.mjs, for the Node server) and its mirror (<project>_web.mjs, for the page and the
# card). Displays: projects/<project>/esphome/devices/<project>.yaml, and the core's tests/esphome/devices/testbed.yaml.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
emsdk="${EMSDK_DIR:-$HOME/sdk/emsdk}"
esphome_python="${ESPHOME_PYTHON:-$HOME/esphome/venv/bin/python}"

# The shared YAML of every display, by name.
declare -A displays
for yaml in "$root"/projects/*/esphome/devices/*.yaml; do
  project="$(basename "$(dirname "$(dirname "$(dirname "$yaml")")")")"
  [ "$(basename "$yaml" .yaml)" = "$project" ] && displays[$project]="$yaml"  # not the hardware files
done
displays[testbed]="$root/tests/esphome/devices/testbed.yaml"

# Arguments: display names, and optionally "sim" or "web" to build only the device or only the mirror.
parts=(sim web)
wanted=()
for argument in "$@"; do
  case "$argument" in
    sim|web) parts=("$argument") ;;
    *) wanted+=("$argument") ;;
  esac
done
[ ${#wanted[@]} -eq 0 ] && wanted=("${!displays[@]}")
targets=(zs_logic)
for project in "${wanted[@]}"; do
  [ -n "${displays[$project]:-}" ] || { echo "unknown display: $project (known: ${!displays[*]})" >&2; exit 1; }
  "$esphome_python" "$root/tools/gen_config.py" --check "${displays[$project]}"
  for part in "${parts[@]}"; do targets+=("${project}_${part}"); done
done

if ! command -v emcc >/dev/null; then
  # emsdk_env.sh writes to stdout and reads undefined variables.
  set +u
  source "$emsdk/emsdk_env.sh" >/dev/null 2>&1
  set -u
fi

generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
emcmake cmake -S "$root" -B "$root/build/wasm" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$root/build/wasm" --target "${targets[@]}"

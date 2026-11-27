#!/bin/bash
# Builds to WebAssembly in build/wasm/, for every display of projects/: its configuration first
# (tools/gen_config.py, validated by ESPHome, in build/generated/<project>/), then its simulated device
# (<project>_sim.mjs, for the Node server) and its mirror (<project>_web.mjs, for the page and the card).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
emsdk="${EMSDK_DIR:-$HOME/sdk/emsdk}"

if ! command -v emcc >/dev/null; then
  # emsdk_env.sh writes to stdout and reads undefined variables.
  set +u
  source "$emsdk/emsdk_env.sh" >/dev/null 2>&1
  set -u
fi

esphome_python="${ESPHOME_PYTHON:-$HOME/esphome/venv/bin/python}"
for yaml in "$root"/projects/*/esphome/devices/*.yaml; do
  project="$(basename "$(dirname "$(dirname "$(dirname "$yaml")")")")"
  [ "$(basename "$yaml" .yaml)" = "$project" ] || continue  # the shared YAML only, not the hardware files
  "$esphome_python" "$root/tools/gen_config.py" "$yaml"
done
# The test display of the core (192 x 64, tests/esphome/devices/testbed.yaml).
"$esphome_python" "$root/tools/gen_config.py" "$root/tests/esphome/devices/testbed.yaml"

generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
emcmake cmake -S "$root" -B "$root/build/wasm" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$root/build/wasm"

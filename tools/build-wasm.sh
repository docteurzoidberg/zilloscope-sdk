#!/bin/bash
# Builds the shared logic to WebAssembly in build/wasm/. For now the library only (libzs_logic.a); the simulator
# and the card mirrors come with the controller (step S2 of the plan).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
emsdk="${EMSDK_DIR:-$HOME/sdk/emsdk}"

if ! command -v emcc >/dev/null; then
  # emsdk_env.sh writes to stdout and reads undefined variables.
  set +u
  source "$emsdk/emsdk_env.sh" >/dev/null 2>&1
  set -u
fi

generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
emcmake cmake -S "$root" -B "$root/build/wasm" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$root/build/wasm"

#!/bin/bash
# Gathers what Home Assistant serves under /local/zilloscope/ in build/card/: the card (zilloscope-card.js, built by
# `npm run card` in web/) and the mirror module of every display built to WebAssembly (<project>.js, from
# build/wasm/<project>_web.mjs, one file with its WebAssembly inlined). Copy the folder to /config/www/zilloscope/.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="$root/build/card"
mkdir -p "$out"
for module in "$root"/build/wasm/*_web.mjs; do
  project="$(basename "$module" _web.mjs)"
  [ "$project" = testbed ] && continue  # the core's test display: never on Home Assistant
  cp "$module" "$out/$project.js"
done
ls -l "$out" | awk 'NR > 1 { printf "%s  %s KB\n", $NF, int($5 / 1024) }'

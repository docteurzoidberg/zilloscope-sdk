#!/bin/bash
# Deploys the card to Home Assistant: builds the mirror modules of the displays (tools/build-wasm.sh <project> web),
# the card (npm run card in web/), then copies to /config/www/zilloscope/ (Samba share <ZS_HA_SAMBA>\config,
# from .env, see .env.example; through Windows: WSL has no Samba client) only the files whose content differs from Home Assistant's.
#
#   tools/deploy-card.sh [--dry-run] [--no-build] [project…]   (default: every display but testbed)
#
# A mirror module (<project>.js) needs nothing more: the card loads it as <project>.js?v=<fingerprint>, and the
# fingerprint changes with the YAML and with the drawing code (registry.code_digest). The card itself
# (zilloscope-card.js) is a dashboard resource, /local/zilloscope/zilloscope-card.js?v=<n>: when it changed, the
# script says so, and its version must be raised in Home Assistant (skill card-deploy), else browsers keep the old one.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
. "$root/tools/local_env.sh"
share="$(zs_env ZS_HA_SAMBA)\config\www\zilloscope"
powershell=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
dry=
build=yes
projects=()
for argument in "$@"; do
  case "$argument" in
    --dry-run) dry=yes ;;
    --no-build) build= ;;
    -*) echo "usage: deploy-card.sh [--dry-run] [--no-build] [project…]" >&2; exit 2 ;;
    *) projects+=("$argument") ;;
  esac
done
if [ ${#projects[@]} -eq 0 ]; then
  for yaml in "$root"/projects/*/esphome/devices/*.yaml; do
    project="$(basename "$(dirname "$(dirname "$(dirname "$yaml")")")")"
    [ "$(basename "$yaml" .yaml)" = "$project" ] && projects+=("$project")
  done
fi
for project in "${projects[@]}"; do
  [ "$project" = testbed ] && { echo "testbed never goes to Home Assistant" >&2; exit 2; }
done

if [ -n "$build" ]; then
  log="$HOME/.cache/zilloscope-sim/deploy-card.log"
  mkdir -p "$(dirname "$log")"
  if ! { "$root/tools/build-wasm.sh" "${projects[@]}" web && (cd "$root/web" && npm run card); } >"$log" 2>&1; then
    tail -30 "$log" >&2
    echo "build failed (log: $log)" >&2
    exit 1
  fi
fi

files=(zilloscope-card.js)
for project in "${projects[@]}"; do
  [ -f "$root/build/card/$project.js" ] || { echo "no build/card/$project.js (build it first)" >&2; exit 1; }
  files+=("$project.js")
done

# The SHA-256 of each file on Home Assistant ("-" when absent), then the copy of the ones that differ.
source=$(wslpath -w "$root/build/card")
list=$(printf "'%s'," "${files[@]}")
cd /mnt/c  # powershell.exe warns when started from a WSL path
remote=$("$powershell" -NoProfile -Command "
\$ErrorActionPreference = 'Stop'
foreach (\$f in ${list%,}) {
  \$p = Join-Path '$share' \$f
  if (Test-Path -LiteralPath \$p) { '{0} {1}' -f \$f, (Get-FileHash -Algorithm SHA256 -LiteralPath \$p).Hash.ToLower() }
  else { '{0} -' -f \$f }
}" | tr -d '\r')

changed=()
for f in "${files[@]}"; do
  local_hash=$(sha256sum "$root/build/card/$f" | cut -d' ' -f1)
  remote_hash=$(awk -v f="$f" '$1 == f { print $2 }' <<<"$remote")
  if [ "$local_hash" = "$remote_hash" ]; then
    echo "  $f: unchanged"
  else
    [ "$remote_hash" = - ] && echo "  $f: absent from Home Assistant" || echo "  $f: changed"
    changed+=("$f")
  fi
done
for project in "${projects[@]}"; do
  fingerprint=$(sed -n 's/.*"fingerprint": "\([0-9a-f]*\)".*/\1/p' "$root/build/generated/$project/config.json")
  echo "  $project.js: fingerprint $fingerprint"
done
[ ${#changed[@]} -eq 0 ] && { echo "nothing to copy"; exit 0; }
[ -n "$dry" ] && { echo "dry run: nothing copied"; exit 0; }

list=$(printf "'%s'," "${changed[@]}")
"$powershell" -NoProfile -Command "
\$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force '$share' | Out-Null
foreach (\$f in ${list%,}) { Copy-Item -Force (Join-Path '$source' \$f) (Join-Path '$share' \$f) }" </dev/null
echo "copied to $share: ${changed[*]}"
for f in "${changed[@]}"; do
  [ "$f" = zilloscope-card.js ] && echo "zilloscope-card.js changed: raise the version of its dashboard resource (?v=)"
done
exit 0

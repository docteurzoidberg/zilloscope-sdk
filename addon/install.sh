#!/usr/bin/env bash
# Copies the add-on (built by build.sh) into Home Assistant's Samba share \\homeassistant.local\addons\zilloscope_cast,
# through Windows (WSL has no Samba client). Only zilloscope_cast/ goes: never the Rust sources nor target/. Then, in
# Home Assistant: install it the first time, or update / rebuild it.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)/zilloscope_cast
share='\\homeassistant.local\addons\zilloscope_cast'
powershell=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
files=(config.yaml Dockerfile run.sh DOCS.md translations/en.yaml translations/fr.yaml bin/zilloscope-relay
       bin/zilloscope-cast)

for f in "${files[@]}"; do
    [ -e "$here/$f" ] || { echo "missing $f (run build.sh first)" >&2; exit 1; }
done

source=$(wslpath -w "$here")
list=$(printf "'%s'," "${files[@]//\//\\}")
cd /mnt/c  # powershell.exe warns when started from a WSL path
"$powershell" -NoProfile -Command "
\$ErrorActionPreference = 'Stop'
\$src = '$source'; \$dst = '$share'
foreach (\$dir in '', 'translations', 'bin') { New-Item -ItemType Directory -Force (Join-Path \$dst \$dir) | Out-Null }
foreach (\$f in ${list%,}) {
    Copy-Item -Force (Join-Path \$src \$f) (Join-Path \$dst \$f)
}
Get-ChildItem -Recurse -File \$dst | ForEach-Object { '  {0}  {1} bytes' -f \$_.FullName.Substring(\$dst.Length + 1), \$_.Length }
"
echo "copied to $share"

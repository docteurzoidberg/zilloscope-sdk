#!/bin/bash
# Builds and runs the native tests of the shared code in build/native/: E1.31 packets, placement and the
# arbitration scenarios shared with the relay (tests/e131-arbitration/).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
cmake -S "$root" -B "$root/build/native" "${generator[@]}" -DCMAKE_BUILD_TYPE=Debug >/dev/null
cmake --build "$root/build/native" --target zs_e131_test
"$root/build/native/zs_e131_test" "$root/tests/e131-arbitration"

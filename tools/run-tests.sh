#!/bin/bash
# Builds and runs the native tests of the shared code in build/native/: E1.31 packets, placement and the
# arbitration scenarios shared with the relay (tests/e131-arbitration/); the controller and its stream mode with the
# test project (tests/test_project.h), at 35 x 25 and 192 x 64; the Zillominee's effects (fire against its original, aquarium stateless).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
cmake -S "$root" -B "$root/build/native" "${generator[@]}" -DCMAKE_BUILD_TYPE=Debug >/dev/null
cmake --build "$root/build/native"
"$root/build/native/zs_e131_test" "$root/tests/e131-arbitration"
"$root/build/native/zs_controller_test"
"$root/build/native/zs_stream_mode_test"
"$root/build/native/zs_zillominee_effects_test"

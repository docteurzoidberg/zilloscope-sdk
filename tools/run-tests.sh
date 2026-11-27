#!/bin/bash
# Builds and runs the native tests of the shared code in build/native/: E1.31 packets, placement and the
# arbitration scenarios shared with the relay (tests/e131-arbitration/); the controller and its stream mode with the
# test project (tests/test_project.h), at 35 x 25 and 192 x 64; the Zillominee's effects (fire against its original, aquarium stateless);
# Megazillo's witness (projects/megazillo/tests/witness/; --record-witness rewrites it after a deliberate change).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
esphome_python="${ESPHOME_PYTHON:-$HOME/esphome/venv/bin/python}"
# The configuration the witness replays on (build/generated/megazillo/).
"$esphome_python" "$root/tools/gen_config.py" "$root/projects/megazillo/esphome/devices/megazillo.yaml" >/dev/null
generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
cmake -S "$root" -B "$root/build/native" "${generator[@]}" -DCMAKE_BUILD_TYPE=Debug >/dev/null
cmake --build "$root/build/native"
"$root/build/native/zs_e131_test" "$root/tests/e131-arbitration"
"$root/build/native/zs_controller_test"
"$root/build/native/zs_stream_mode_test"
"$root/build/native/zs_zillominee_effects_test"
witness="$root/projects/megazillo/tests/witness"
if [ "${1:-}" = --record-witness ]; then
  "$root/build/native/zs_megazillo_witness_test" "$witness/scenario.txt" "$witness/megazillo-port.witness" --record
else
  "$root/build/native/zs_megazillo_witness_test" "$witness/scenario.txt" "$witness/megazillo-port.witness" \
    --original "$witness/megazillo.witness"
fi

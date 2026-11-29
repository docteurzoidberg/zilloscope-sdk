#!/bin/bash
# Relay to tools/build_wasm.py, which replaces this script (same arguments, same output); kept while the skills and
# the other scripts still call it.
exec python3 "$(dirname "${BASH_SOURCE[0]}")/build_wasm.py" "$@"

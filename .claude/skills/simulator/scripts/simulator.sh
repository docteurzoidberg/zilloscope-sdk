#!/bin/bash
# Relay to tools/simulator.py, which replaces this script (same arguments, same output); kept while the skill
# still calls it.
exec python3 "$(dirname "${BASH_SOURCE[0]}")/../../../../tools/simulator.py" "$@"

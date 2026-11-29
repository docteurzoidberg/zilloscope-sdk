#!/usr/bin/env bash
# Relay to tools/build_addon.py, which replaces this script (same arguments, same output); kept while the skills
# still call it.
exec python3 "$(dirname "$0")/../tools/build_addon.py" "$@"

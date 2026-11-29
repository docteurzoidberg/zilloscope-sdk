#!/usr/bin/env bash
# Relay to tools/deploy_addon.py, which replaces this script; kept while the skills still call it.
exec python3 "$(dirname "$0")/../tools/deploy_addon.py" "$@"

#!/usr/bin/env bash
# Relay to addon/install.py, which replaces this script; kept while the skills still call it.
exec python3 "$(dirname "$0")/install.py" "$@"

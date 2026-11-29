#!/bin/bash
# Relay to tools/run_tests.py, which replaces this script (same arguments, same output); kept while the skills and
# the other scripts still call it.
exec python3 "$(dirname "${BASH_SOURCE[0]}")/run_tests.py" "$@"

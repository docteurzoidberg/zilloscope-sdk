#!/bin/bash
# Relay to tools/build_card.py, which replaces this script (same output); kept while the skills still name it.
exec python3 "$(dirname "${BASH_SOURCE[0]}")/build_card.py" "$@"

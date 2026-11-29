#!/bin/bash
# Relay to tools/deploy_card.py, which replaces this script (same arguments, same output); kept while the skills
# still call it.
exec python3 "$(dirname "${BASH_SOURCE[0]}")/deploy_card.py" "$@"

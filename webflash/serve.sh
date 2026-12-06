#!/bin/sh
# Serve the flasher on port 8723 (no caching). ./serve.sh = this computer only, ./serve.sh lan = whole network.
exec python3 "$(dirname "$0")/serve.py" "$@"

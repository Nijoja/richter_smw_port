#!/bin/sh
# play.sh - launch run/smw (Linux entry point; see docs/LAUNCHER.md)
# Usage: ./play.sh [--safe] [--trace] [--policy VALUES]  (all args pass through)
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
for PY in python3 python; do
  if command -v "$PY" >/dev/null 2>&1 && "$PY" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)' 2>/dev/null; then
    exec "$PY" "$ROOT/tools/forge.py" launch "$@"
  fi
done
echo "ERROR: Python 3.11+ not found. Install Python 3.11+, then run ./setup.sh once." >&2
exit 127

#!/bin/sh
# doctor.sh - preflight only: versions, hashes, missing files (see docs/TROUBLESHOOTING.md)
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
for PY in python3 python; do
  if command -v "$PY" >/dev/null 2>&1 && "$PY" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)' 2>/dev/null; then
    exec "$PY" "$ROOT/tools/forge.py" doctor "$@"
  fi
done
echo "ERROR: Python 3.11+ not found. Install Python 3.11+, then run:" >&2
echo "  python3 -m pip install -r \"$ROOT/requirements.txt\"" >&2
exit 127

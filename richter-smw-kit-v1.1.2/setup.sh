#!/bin/sh
# setup.sh - build run/ from your own media in inputs/ (see START-HERE.txt)
# Usage: ./setup.sh [--disc PATH] [--rom PATH] [--clean] [--reuse-extract] [--strict]
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
for PY in python3 python; do
  if command -v "$PY" >/dev/null 2>&1 && "$PY" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)' 2>/dev/null; then
    exec "$PY" "$ROOT/tools/forge.py" setup "$@"
  fi
done
echo "ERROR: Python 3.11+ not found. Install Python 3.11+, then run:" >&2
echo "  python3 -m pip install -r \"$ROOT/requirements.txt\"" >&2
exit 127

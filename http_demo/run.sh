#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/../env.sh"

ROOT="${ROOT:-$SCRIPT_DIR/public}"
PORT="${PORT:-8080}"

exec "$SCRIPT_DIR/build/http_demo" --root="$ROOT" --port="$PORT" "$@"

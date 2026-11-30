#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/../env.sh"

cmake -S "$SCRIPT_DIR" -B "$SCRIPT_DIR/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build "$SCRIPT_DIR/build" -j "${JOBS:-$(nproc)}"

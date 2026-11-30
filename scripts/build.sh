#!/usr/bin/env bash
# Configure and build ImageNote with Ninja. External dependencies (brpc,
# GoogleTest, protobuf, gflags, leveldb) are provided by env.sh.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

# shellcheck source=/dev/null
source "${ROOT}/env.sh"

cmake -S "${ROOT}" -B "${ROOT}/build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build "${ROOT}/build"

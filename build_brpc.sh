#!/usr/bin/env bash
# Rebuild brpc using the user-local dependencies.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=env.sh
source "$SCRIPT_DIR/env.sh"

JOBS="${JOBS:-$(nproc)}"
GENERATOR="${GENERATOR:-Ninja}"

cmake -S "$BRPC_SRC" -B "$BRPC_BUILD" -G "$GENERATOR" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_PREFIX_PATH="$BRPC_DEPS" \
    -DCMAKE_INCLUDE_PATH="$BRPC_DEPS/include" \
    -DCMAKE_LIBRARY_PATH="$BRPC_DEPS/lib" \
    -DCMAKE_PROGRAM_PATH="$BRPC_DEPS/bin" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DBUILD_SHARED_LIBS=ON \
    -DBUILD_UNIT_TESTS=OFF \
    -DDOWNLOAD_GTEST=OFF

cmake --build "$BRPC_BUILD" -j "$JOBS"

echo
echo "Build complete:"
ls -lh "$BRPC_LIB"/libbrpc.*
echo "Headers: $BRPC_INCLUDE"
echo "Tools:   $BRPC_BUILD/output/bin"

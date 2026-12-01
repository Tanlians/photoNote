#!/usr/bin/env bash
# Source this file before building or running brpc tools/examples:
#   source /home/land/lllttt/imagenote_phase1/env.sh
#
# Dependencies are installed under .deps/prefix (user-local, no sudo needed).

BRPC_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BRPC_DEPS="$BRPC_ROOT/.deps/prefix"
BRPC_SRC="$BRPC_ROOT/brpc-1.18.0"
BRPC_BUILD="$BRPC_SRC/build"
BRPC_INCLUDE="$BRPC_BUILD/output/include"
BRPC_LIB="$BRPC_BUILD/output/lib"

export BRPC_ROOT BRPC_DEPS BRPC_SRC BRPC_BUILD BRPC_INCLUDE BRPC_LIB
export PATH="$BRPC_DEPS/bin${PATH:+:$PATH}"
export LD_LIBRARY_PATH="$BRPC_DEPS/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export CMAKE_PREFIX_PATH="$BRPC_DEPS:$BRPC_BUILD/output${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
export PKG_CONFIG_PATH="$BRPC_DEPS/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

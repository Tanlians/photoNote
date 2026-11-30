#!/usr/bin/env bash
# Run unit tests (CTest label "unit"). Build first with scripts/build.sh.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

# shellcheck source=/dev/null
source "${ROOT}/env.sh"

ctest --test-dir "${ROOT}/build" --output-on-failure -L unit

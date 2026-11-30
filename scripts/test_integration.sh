#!/usr/bin/env bash
# Run integration tests (CTest label "integration"). No integration tests
# exist in the Phase 1 baseline; CTest then reports that no tests matched.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

# shellcheck source=/dev/null
source "${ROOT}/env.sh"

ctest --test-dir "${ROOT}/build" --output-on-failure -L integration

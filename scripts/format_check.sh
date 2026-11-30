#!/usr/bin/env bash
# Verify formatting of project-owned tracked and new C++ files. The untouched
# reference demo under http_demo/ is excluded. Exits 2 when clang-format is
# unavailable so CI never silently skips the check. Install clang-format 14
# separately (not handled by this script).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

# env.sh puts the user-local clang-format-14 in PATH.
# shellcheck source=/dev/null
source "${ROOT}/env.sh"

FORMATTER=""
for candidate in clang-format clang-format-14; do
  if command -v "${candidate}" >/dev/null 2>&1; then
    FORMATTER="$(command -v "${candidate}")"
    break
  fi
done

if [[ -z "${FORMATTER}" ]]; then
  echo "error: clang-format not found (looked for clang-format, clang-format-14)." >&2
  echo "error: install clang-format 14; formatting check was NOT run." >&2
  exit 2
fi

mapfile -d '' -t files < <(
  git -C "${ROOT}" ls-files -z --cached --others --exclude-standard -- \
    '*.cpp' '*.cc' '*.cxx' '*.h' '*.hpp' '*.hh' '*.hxx' '*.inl' \
    ':(exclude)http_demo/**'
)

if [[ ${#files[@]} -eq 0 ]]; then
  echo "No C++ files to check."
  exit 0
fi

cd "${ROOT}"
"${FORMATTER}" --style=file --dry-run --Werror "${files[@]}"
echo "Formatting check passed for ${#files[@]} file(s)."

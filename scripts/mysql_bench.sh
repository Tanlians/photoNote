#!/usr/bin/env bash
# Read-only MySQL benchmark for the notes list query. sysbench is not bundled;
# mysqlslap ships with the local MySQL distribution and is sufficient for a
# repeatable query-level baseline.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
CONFIG="${ROOT}/config/imagenote.conf"
CONCURRENCY=8
ITERATIONS=3
QUERIES=2000

usage() {
  cat <<'EOF'
Usage: scripts/mysql_bench.sh [--concurrency N] [--iterations N] [--queries N]

Runs the notes-list read query with mysqlslap against the configured local
MySQL database. This is a query-level baseline, not an end-to-end API test.

Options:
  --concurrency N  Client count (default 8)
  --iterations N   Iterations (default 3)
  --queries N      Queries per iteration (default 2000)
  -h, --help       Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --concurrency)
      [[ $# -ge 2 ]] || { echo "error: --concurrency requires a value" >&2; exit 2; }
      CONCURRENCY="$2"
      shift 2
      ;;
    --iterations)
      [[ $# -ge 2 ]] || { echo "error: --iterations requires a value" >&2; exit 2; }
      ITERATIONS="$2"
      shift 2
      ;;
    --queries)
      [[ $# -ge 2 ]] || { echo "error: --queries requires a value" >&2; exit 2; }
      QUERIES="$2"
      shift 2
      ;;
    -h | --help)
      usage
      exit 0
      ;;
    *)
      echo "error: unknown argument: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

config_value() {
  local key="$1"
  local fallback="$2"
  local value=""
  if [[ -f "${CONFIG}" ]]; then
    value="$(sed -n "s/^${key}=//p" "${CONFIG}" | tail -n 1)"
  fi
  printf '%s' "${value:-${fallback}}"
}

if [[ -f "${ROOT}/.deps/mysql-data/test.env" ]]; then
  # shellcheck source=/dev/null
  source "${ROOT}/.deps/mysql-data/test.env"
fi
if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" && -n "${IMAGENOTE_TEST_MYSQL_PASSWORD:-}" ]]; then
  IMAGENOTE_MYSQL_PASSWORD="${IMAGENOTE_TEST_MYSQL_PASSWORD}"
fi
if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" ]]; then
  echo "error: IMAGENOTE_MYSQL_PASSWORD is required for mysqlslap" >&2
  exit 1
fi

DB_HOST="${IMAGENOTE_MYSQL_HOST:-$(config_value mysql.host 127.0.0.1)}"
DB_PORT="${IMAGENOTE_MYSQL_PORT:-$(config_value mysql.port 3306)}"
DB_NAME="${IMAGENOTE_MYSQL_DATABASE:-$(config_value mysql.database imagenote)}"
DB_USER="${IMAGENOTE_MYSQL_USER:-$(config_value mysql.user imagenote)}"

MYSQLSLAP_BIN=""
for candidate in mysqlslap "${ROOT}/.deps/root/usr/bin/mysqlslap"; do
  if command -v "${candidate}" >/dev/null 2>&1 || [[ -x "${candidate}" ]]; then
    MYSQLSLAP_BIN="${candidate}"
    break
  fi
done
if [[ -z "${MYSQLSLAP_BIN}" ]]; then
  echo "error: mysqlslap not found (expected on PATH or .deps/root/usr/bin)" >&2
  exit 1
fi

QUERY="SELECT id, author_user_id, title, content, created_at, updated_at FROM \`${DB_NAME}\`.notes ORDER BY created_at DESC, id DESC LIMIT 21"

echo "mysqlslap database=${DB_NAME} concurrency=${CONCURRENCY} iterations=${ITERATIONS} queries=${QUERIES}"
OUTPUT_FILE="$(mktemp)"
trap 'rm -f "${OUTPUT_FILE}"' EXIT
set +e
MYSQL_PWD="${IMAGENOTE_MYSQL_PASSWORD}" "${MYSQLSLAP_BIN}" \
  --protocol=tcp -h "${DB_HOST}" -P "${DB_PORT}" -u "${DB_USER}" \
  --create-schema="${DB_NAME}" --no-drop \
  --concurrency="${CONCURRENCY}" --iterations="${ITERATIONS}" \
  --number-of-queries="${QUERIES}" --query="${QUERY}" 2>&1 | tee "${OUTPUT_FILE}"
STATUS=${PIPESTATUS[0]}
set -e
if [[ "${STATUS}" -ne 0 ]] || grep -q "Cannot run query" "${OUTPUT_FILE}"; then
  echo "error: mysqlslap could not run the benchmark query" >&2
  exit 1
fi

#!/usr/bin/env bash
# Restore a snapshot created by scripts/backup.sh. Refuses to overwrite data
# without --yes. The current uploads directory is moved aside before extraction.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
CONFIG="${ROOT}/config/imagenote.conf"
FROM=""
DB_NAME=""
UPLOAD_ROOT=""
CONFIRMED=false

usage() {
  cat <<'EOF'
Usage: scripts/restore.sh --from DIR --yes [--database NAME] [--uploads-root DIR]

Restores db.sql.gz (required) and uploads.tar.gz (if present) from a backup
directory. The target database must already have the expected schema or be
creatable by the current user. Existing uploads are moved to
<uploads-root>.pre-restore-<UTC timestamp> instead of being deleted.

Options:
  --from DIR          Backup snapshot directory
  --database NAME     Override the configured MySQL database
  --uploads-root DIR  Override storage.root
  --yes               Required confirmation
  -h, --help          Show this help

Environment:
  IMAGENOTE_MYSQL_PASSWORD  required unless .deps/mysql-data/test.env exists
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --from)
      [[ $# -ge 2 ]] || { echo "error: --from requires a directory" >&2; exit 2; }
      FROM="$2"
      shift 2
      ;;
    --database)
      [[ $# -ge 2 ]] || { echo "error: --database requires a name" >&2; exit 2; }
      DB_NAME="$2"
      shift 2
      ;;
    --uploads-root)
      [[ $# -ge 2 ]] || { echo "error: --uploads-root requires a directory" >&2; exit 2; }
      UPLOAD_ROOT="$2"
      shift 2
      ;;
    --yes)
      CONFIRMED=true
      shift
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

if [[ "${CONFIRMED}" != "true" ]]; then
  echo "error: restore is destructive; re-run with --yes" >&2
  exit 2
fi
if [[ -z "${FROM}" || ! -d "${FROM}" || ! -f "${FROM}/db.sql.gz" ]]; then
  echo "error: --from must point to a backup directory containing db.sql.gz" >&2
  exit 2
fi
if [[ -f "${FROM}/SHA256SUMS" ]]; then
  echo "verifying backup checksums..."
  (cd "${FROM}" && sha256sum -c SHA256SUMS)
else
  echo "warning: SHA256SUMS missing; skipping integrity check" >&2
fi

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
  echo "error: IMAGENOTE_MYSQL_PASSWORD is required for restore" >&2
  exit 1
fi

DB_HOST="${IMAGENOTE_MYSQL_HOST:-$(config_value mysql.host 127.0.0.1)}"
DB_PORT="${IMAGENOTE_MYSQL_PORT:-$(config_value mysql.port 3306)}"
DB_USER="${IMAGENOTE_MYSQL_USER:-$(config_value mysql.user imagenote)}"
DB_NAME="${DB_NAME:-$(config_value mysql.database imagenote)}"
if [[ ! "${DB_NAME}" =~ ^[A-Za-z0-9_]+$ ]]; then
  echo "error: invalid database name: ${DB_NAME}" >&2
  exit 2
fi
UPLOAD_ROOT="${UPLOAD_ROOT:-$(config_value storage.root ./var/uploads)}"
case "${UPLOAD_ROOT}" in
  /*) ;;
  *) UPLOAD_ROOT="${ROOT}/${UPLOAD_ROOT}" ;;
esac

MYSQL_BIN=""
for candidate in mysql "${ROOT}/.deps/root/usr/bin/mysql"; do
  if command -v "${candidate}" >/dev/null 2>&1 || [[ -x "${candidate}" ]]; then
    MYSQL_BIN="${candidate}"
    break
  fi
done
if [[ -z "${MYSQL_BIN}" ]]; then
  echo "error: mysql client not found (expected on PATH or .deps/root/usr/bin)" >&2
  exit 1
fi

echo "restoring database ${DB_NAME} from ${FROM}/db.sql.gz..."
MYSQL_PWD="${IMAGENOTE_MYSQL_PASSWORD}" "${MYSQL_BIN}" \
  --protocol=tcp -h "${DB_HOST}" -P "${DB_PORT}" -u "${DB_USER}" \
  -e "CREATE DATABASE IF NOT EXISTS \`${DB_NAME}\` DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_ai_ci"
gzip -dc "${FROM}/db.sql.gz" | MYSQL_PWD="${IMAGENOTE_MYSQL_PASSWORD}" "${MYSQL_BIN}" \
  --protocol=tcp -h "${DB_HOST}" -P "${DB_PORT}" -u "${DB_USER}" "${DB_NAME}"

if [[ -f "${FROM}/uploads.tar.gz" ]]; then
  echo "restoring uploads into ${UPLOAD_ROOT}..."
  mkdir -p "$(dirname "${UPLOAD_ROOT}")"
  if [[ -d "${UPLOAD_ROOT}" ]] && [[ -n "$(ls -A "${UPLOAD_ROOT}" 2>/dev/null)" ]]; then
    SIDECAR="${UPLOAD_ROOT%/}.pre-restore-$(date -u +%Y%m%dT%H%M%SZ)"
    mv "${UPLOAD_ROOT}" "${SIDECAR}"
    echo "existing uploads moved to ${SIDECAR}"
  fi
  mkdir -p "${UPLOAD_ROOT}"
  tar -xzf "${FROM}/uploads.tar.gz" -C "${UPLOAD_ROOT}"
else
  echo "no uploads.tar.gz in snapshot; uploads left unchanged"
fi

echo "restore complete: database=${DB_NAME} uploads=${UPLOAD_ROOT}"

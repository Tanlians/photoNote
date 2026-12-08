#!/usr/bin/env bash
# Create a consistent ImageNote backup: MySQL dump, uploads archive, manifest
# and checksums. The destination is local by default; set
# IMAGENOTE_BACKUP_REMOTE to an rsync target to copy the snapshot off-machine.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
CONFIG="${ROOT}/config/imagenote.conf"
DEST="${IMAGENOTE_BACKUP_DIR:-${ROOT}/var/backups}"
INCLUDE_UPLOADS=true

usage() {
  cat <<'EOF'
Usage: scripts/backup.sh [--dest DIR] [--no-uploads]

Creates var/backups/<UTC timestamp>/ containing:
  db.sql.gz       consistent MySQL dump (single transaction)
  uploads.tar.gz  local object storage archive
  manifest.txt    snapshot metadata
  SHA256SUMS      checksums for both files

Options:
  --dest DIR        Destination directory (default: var/backups)
  --no-uploads      Skip the uploads archive
  -h, --help        Show this help

Environment:
  IMAGENOTE_MYSQL_PASSWORD  required unless .deps/mysql-data/test.env exists
  IMAGENOTE_BACKUP_REMOTE   optional rsync target, e.g. backup-host:/srv/photoNote
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dest)
      [[ $# -ge 2 ]] || { echo "error: --dest requires a directory" >&2; exit 2; }
      DEST="$2"
      shift 2
      ;;
    --no-uploads)
      INCLUDE_UPLOADS=false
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
  echo "error: IMAGENOTE_MYSQL_PASSWORD is required for mysqldump" >&2
  exit 1
fi

DB_HOST="${IMAGENOTE_MYSQL_HOST:-$(config_value mysql.host 127.0.0.1)}"
DB_PORT="${IMAGENOTE_MYSQL_PORT:-$(config_value mysql.port 3306)}"
DB_NAME="${IMAGENOTE_MYSQL_DATABASE:-$(config_value mysql.database imagenote)}"
DB_USER="${IMAGENOTE_MYSQL_USER:-$(config_value mysql.user imagenote)}"
UPLOAD_ROOT="$(config_value storage.root ./var/uploads)"
case "${UPLOAD_ROOT}" in
  /*) ;;
  *) UPLOAD_ROOT="${ROOT}/${UPLOAD_ROOT}" ;;
esac

MYSQLDUMP_BIN=""
for candidate in mysqldump "${ROOT}/.deps/root/usr/bin/mysqldump"; do
  if command -v "${candidate}" >/dev/null 2>&1 || [[ -x "${candidate}" ]]; then
    MYSQLDUMP_BIN="${candidate}"
    break
  fi
done
if [[ -z "${MYSQLDUMP_BIN}" ]]; then
  echo "error: mysqldump not found (expected on PATH or .deps/root/usr/bin)" >&2
  exit 1
fi

STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
OUT_DIR="${DEST%/}/${STAMP}"
umask 077
mkdir -p "${OUT_DIR}"

echo "creating database dump..."
MYSQL_PWD="${IMAGENOTE_MYSQL_PASSWORD}" "${MYSQLDUMP_BIN}" \
  --protocol=tcp -h "${DB_HOST}" -P "${DB_PORT}" -u "${DB_USER}" \
  --single-transaction --quick --routines --triggers --no-tablespaces \
  --default-character-set=utf8mb4 "${DB_NAME}" | gzip -c >"${OUT_DIR}/db.sql.gz"
test -s "${OUT_DIR}/db.sql.gz"

if [[ "${INCLUDE_UPLOADS}" == "true" ]]; then
  if [[ -d "${UPLOAD_ROOT}" ]]; then
    echo "archiving uploads..."
    tar -czf "${OUT_DIR}/uploads.tar.gz" -C "${UPLOAD_ROOT}" .
  else
    echo "uploads directory ${UPLOAD_ROOT} does not exist; writing empty archive"
    tar -czf "${OUT_DIR}/uploads.tar.gz" -T /dev/null
  fi
fi

{
  echo "created_at=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "host=$(hostname)"
  echo "git_commit=$(git -C "${ROOT}" rev-parse HEAD 2>/dev/null || echo unknown)"
  echo "database=${DB_NAME}"
  echo "mysql_host=${DB_HOST}"
  echo "mysql_port=${DB_PORT}"
  echo "upload_root=${UPLOAD_ROOT}"
} >"${OUT_DIR}/manifest.txt"

(
  cd "${OUT_DIR}"
  sha256sum db.sql.gz >SHA256SUMS
  if [[ -f uploads.tar.gz ]]; then
    sha256sum uploads.tar.gz >>SHA256SUMS
  fi
)

if [[ -n "${IMAGENOTE_BACKUP_REMOTE:-}" ]]; then
  echo "copying snapshot to ${IMAGENOTE_BACKUP_REMOTE}..."
  rsync -a "${OUT_DIR}/" "${IMAGENOTE_BACKUP_REMOTE%/}/${STAMP}/"
fi

echo "backup complete: ${OUT_DIR}"
du -h "${OUT_DIR}"/* | sed 's/^/  /'
echo "restore with: scripts/restore.sh --from ${OUT_DIR} --yes"

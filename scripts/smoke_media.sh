#!/usr/bin/env bash
# Phase 3 Media HTTP smoke test. Uses local MySQL/Redis test services.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
# shellcheck source=/dev/null
source "${ROOT}/env.sh"

if [[ -f "${ROOT}/.deps/mysql-data/test.env" ]]; then
  # shellcheck source=/dev/null
  source "${ROOT}/.deps/mysql-data/test.env"
fi
if [[ -n "${IMAGENOTE_TEST_MYSQL_PASSWORD:-}" ]]; then
  export IMAGENOTE_MYSQL_PASSWORD="${IMAGENOTE_TEST_MYSQL_PASSWORD}"
fi
if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" ]]; then
  echo "FAIL: set IMAGENOTE_MYSQL_PASSWORD or provide .deps/mysql-data/test.env" >&2
  exit 1
fi

MYSQL_HOST="${IMAGENOTE_TEST_MYSQL_HOST:-127.0.0.1}"
MYSQL_PORT="${IMAGENOTE_TEST_MYSQL_PORT:-3307}"
MYSQL_DB="${IMAGENOTE_TEST_MYSQL_DATABASE:-imagenote_test}"
MYSQL_USER="${IMAGENOTE_TEST_MYSQL_USER:-imagenote}"
REDIS_HOST="${IMAGENOTE_TEST_REDIS_HOST:-127.0.0.1}"
REDIS_PORT="${IMAGENOTE_TEST_REDIS_PORT:-6379}"

if ! (exec 3<>"/dev/tcp/${MYSQL_HOST}/${MYSQL_PORT}") 2>/dev/null; then
  echo "FAIL: MySQL is not listening on ${MYSQL_HOST}:${MYSQL_PORT}" >&2
  exit 1
fi

TMP_DIR="$(mktemp -d)"
SERVER_PID=""
cleanup() {
  if [[ -n "${SERVER_PID}" ]] && kill -0 "${SERVER_PID}" 2>/dev/null; then
    kill -TERM "${SERVER_PID}" 2>/dev/null || true
    for _ in $(seq 1 50); do
      kill -0 "${SERVER_PID}" 2>/dev/null || break
      sleep 0.1
    done
    kill -KILL "${SERVER_PID}" 2>/dev/null || true
    wait "${SERVER_PID}" 2>/dev/null || true
  fi
  rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

CONFIG="${TMP_DIR}/imagenote.conf"
IDENTITY_CONFIG="${TMP_DIR}/identity.conf"
LOG="${TMP_DIR}/server.log"
UPLOAD_ROOT="${TMP_DIR}/uploads"
mkdir -p "${UPLOAD_ROOT}"

cat >"${CONFIG}" <<EOF
server.port=18184
server.internal_port=18185
server.num_threads=4
server.max_concurrency=200
server.idle_timeout_sec=30
server.max_body_size=12582912
server.pid_file=

mysql.host=${MYSQL_HOST}
mysql.port=${MYSQL_PORT}
mysql.database=${MYSQL_DB}
mysql.user=${MYSQL_USER}
mysql.connection_type=pooled
mysql.timeout_ms=1000
mysql.connect_timeout_ms=1000
mysql.charset=utf8mb4_general_ci

redis.host=${REDIS_HOST}
redis.port=${REDIS_PORT}
redis.timeout_ms=200
redis.connect_timeout_ms=200
redis.key_prefix=imagenote:media-smoke:

storage.root=${UPLOAD_ROOT}
storage.public_base_url=http://127.0.0.1:18184/uploads
storage.max_object_bytes=10485760
storage.worker_threads=2
storage.queue_capacity=32

log.level=info
log.sink=stderr
EOF

cat >"${IDENTITY_CONFIG}" <<'EOF'
session.ttl_seconds=3600
password.iterations=5000
password.hash_workers=2
password.queue_capacity=32
token.bytes=32
EOF

"${ROOT}/build/backend/tools/imagenote_migrate" \
  --config="${CONFIG}" --migrations_dir="${ROOT}/migrations" --command=up >/dev/null

"${ROOT}/build/backend/app/imagenote_server" \
  --config="${CONFIG}" --identity_config="${IDENTITY_CONFIG}" >"${LOG}" 2>&1 &
SERVER_PID=$!

ready=0
for _ in $(seq 1 80); do
  if curl -fsS --max-time 1 "http://127.0.0.1:18184/healthz" >/dev/null 2>&1; then
    ready=1
    break
  fi
  sleep 0.2
done
if [[ "${ready}" != "1" ]]; then
  echo "FAIL: server did not become ready" >&2
  cat "${LOG}" >&2 || true
  exit 1
fi

USERNAME="media_smoke_$(date +%s)_$$"
PASSWORD="secret123"
curl -sS --max-time 5 -o "${TMP_DIR}/register.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18184/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\",\"display_name\":\"Media Smoke\"}" \
  >"${TMP_DIR}/register.code"
[[ "$(cat "${TMP_DIR}/register.code")" == "201" ]] || {
  echo "FAIL: register $(cat "${TMP_DIR}/register.code")" >&2
  exit 1
}
curl -sS --max-time 5 -o "${TMP_DIR}/login.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18184/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\"}" \
  >"${TMP_DIR}/login.code"
[[ "$(cat "${TMP_DIR}/login.code")" == "200" ]] || {
  echo "FAIL: login $(cat "${TMP_DIR}/login.code")" >&2
  exit 1
}
TOKEN="$(sed -n 's/.*"token":"\([^"]*\)".*/\1/p' "${TMP_DIR}/login.json" | head -1)"
[[ -n "${TOKEN}" ]] || { echo "FAIL: no token" >&2; exit 1; }

printf '\x89PNG\r\n\x1a\npayload' >"${TMP_DIR}/photo.png"
UPLOAD_CODE="$(curl -sS --max-time 10 -o "${TMP_DIR}/upload.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18184/api/v1/images/upload \
  -H "Authorization: Bearer ${TOKEN}" \
  -F "file=@${TMP_DIR}/photo.png;type=image/png")"
[[ "${UPLOAD_CODE}" == "201" ]] || {
  echo "FAIL: upload ${UPLOAD_CODE}" >&2
  cat "${TMP_DIR}/upload.json" >&2
  exit 1
}
MEDIA_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/upload.json" | head -1)"
URL="$(sed -n 's/.*"url":"\([^"]*\)".*/\1/p' "${TMP_DIR}/upload.json" | head -1)"
[[ -n "${MEDIA_ID}" && -n "${URL}" ]] || { echo "FAIL: upload response missing id/url" >&2; exit 1; }
[[ -n "$(find "${UPLOAD_ROOT}" -type f -print -quit)" ]] || {
  echo "FAIL: uploaded object is missing from storage" >&2
  exit 1
}

GET_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/get.json" -w '%{http_code}' \
  "http://127.0.0.1:18184/api/v1/images/${MEDIA_ID}")"
[[ "${GET_CODE}" == "200" ]] || { echo "FAIL: get media ${GET_CODE}" >&2; exit 1; }
grep -q '"mime_type":"image/png"' "${TMP_DIR}/get.json"

printf 'not an image' >"${TMP_DIR}/evil.png"
BAD_CODE="$(curl -sS --max-time 10 -o /dev/null -w '%{http_code}' \
  -X POST http://127.0.0.1:18184/api/v1/images/upload \
  -H "Authorization: Bearer ${TOKEN}" \
  -F "file=@${TMP_DIR}/evil.png;type=image/png")"
[[ "${BAD_CODE}" == "400" ]] || { echo "FAIL: fake image expected 400, got ${BAD_CODE}" >&2; exit 1; }

DELETE_CODE="$(curl -sS --max-time 10 -o "${TMP_DIR}/delete.json" -w '%{http_code}' \
  -X DELETE "http://127.0.0.1:18184/api/v1/images/${MEDIA_ID}" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${DELETE_CODE}" == "200" ]] || { echo "FAIL: delete media ${DELETE_CODE}" >&2; exit 1; }
[[ -z "$(find "${UPLOAD_ROOT}" -type f -print -quit)" ]] || {
  echo "FAIL: object still exists after delete" >&2
  exit 1
}
AFTER_DELETE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18184/api/v1/images/${MEDIA_ID}")"
[[ "${AFTER_DELETE}" == "404" ]] || { echo "FAIL: deleted media expected 404, got ${AFTER_DELETE}" >&2; exit 1; }

if grep -qF "${TOKEN}" "${LOG}"; then
  echo "FAIL: token leaked into the server log" >&2
  exit 1
fi

echo "PASS: upload, metadata GET, fake-image rejection, storage delete, metadata delete, log redaction"

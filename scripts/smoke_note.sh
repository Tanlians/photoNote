#!/usr/bin/env bash
# Phase 4 Note HTTP smoke test. Uses local MySQL/Redis/storage.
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
server.port=18186
server.internal_port=18187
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
redis.key_prefix=imagenote:note-smoke:

storage.root=${UPLOAD_ROOT}
storage.public_base_url=http://127.0.0.1:18186/uploads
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
  if curl -fsS --max-time 1 "http://127.0.0.1:18186/healthz" >/dev/null 2>&1; then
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

USERNAME="note_smoke_$(date +%s)_$$"
PASSWORD="secret123"
curl -sS --max-time 5 -o "${TMP_DIR}/register.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18186/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\",\"display_name\":\"Note Smoke\"}" \
  >"${TMP_DIR}/register.code"
[[ "$(cat "${TMP_DIR}/register.code")" == "201" ]] || {
  echo "FAIL: register $(cat "${TMP_DIR}/register.code")" >&2
  exit 1
}
USER_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/register.json" | head -1)"
curl -sS --max-time 5 -o "${TMP_DIR}/login.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18186/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\"}" \
  >"${TMP_DIR}/login.code"
[[ "$(cat "${TMP_DIR}/login.code")" == "200" ]] || {
  echo "FAIL: login $(cat "${TMP_DIR}/login.code")" >&2
  exit 1
}
TOKEN="$(sed -n 's/.*"token":"\([^"]*\)".*/\1/p' "${TMP_DIR}/login.json" | head -1)"
[[ -n "${TOKEN}" && -n "${USER_ID}" ]] || { echo "FAIL: missing token/user id" >&2; exit 1; }

printf '\x89PNG\r\n\x1a\npayload' >"${TMP_DIR}/photo.png"
curl -sS --max-time 10 -o "${TMP_DIR}/upload.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18186/api/v1/images/upload \
  -H "Authorization: Bearer ${TOKEN}" \
  -F "file=@${TMP_DIR}/photo.png;type=image/png" >"${TMP_DIR}/upload.code"
[[ "$(cat "${TMP_DIR}/upload.code")" == "201" ]] || {
  echo "FAIL: upload $(cat "${TMP_DIR}/upload.code")" >&2
  cat "${TMP_DIR}/upload.json" >&2
  exit 1
}
MEDIA_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/upload.json" | head -1)"
[[ -n "${MEDIA_ID}" ]] || { echo "FAIL: missing media id" >&2; exit 1; }

CREATE_CODE="$(curl -sS --max-time 10 -o "${TMP_DIR}/note.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18186/api/v1/notes \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d "{\"title\":\"First note\",\"content\":\"hello\",\"media_ids\":[${MEDIA_ID}]}")"
[[ "${CREATE_CODE}" == "201" ]] || {
  echo "FAIL: create note ${CREATE_CODE}" >&2
  cat "${TMP_DIR}/note.json" >&2
  exit 1
}
NOTE_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/note.json" | head -1)"
[[ -n "${NOTE_ID}" ]] || { echo "FAIL: missing note id" >&2; exit 1; }

GET_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/note_get.json" -w '%{http_code}' \
  "http://127.0.0.1:18186/api/v1/notes/${NOTE_ID}")"
[[ "${GET_CODE}" == "200" ]] || { echo "FAIL: get note ${GET_CODE}" >&2; exit 1; }
grep -q '"title":"First note"' "${TMP_DIR}/note_get.json"
grep -q "\"media_ids\":\[${MEDIA_ID}\]" "${TMP_DIR}/note_get.json"
grep -q '"view_count":1' "${TMP_DIR}/note_get.json" || {
  echo "FAIL: detail read did not increment view_count" >&2
  exit 1
}

RANK_LIKES_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/rank_likes.json" -w '%{http_code}' \
  'http://127.0.0.1:18186/api/v1/rankings?sort=likes&limit=1')"
[[ "${RANK_LIKES_CODE}" == "200" ]] || { echo "FAIL: likes ranking ${RANK_LIKES_CODE}" >&2; exit 1; }
grep -q '"sort":"likes"' "${TMP_DIR}/rank_likes.json"
grep -q '"like_count":' "${TMP_DIR}/rank_likes.json"

RANK_VIEWS_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/rank_views.json" -w '%{http_code}' \
  'http://127.0.0.1:18186/api/v1/rankings?sort=views&limit=1')"
[[ "${RANK_VIEWS_CODE}" == "200" ]] || { echo "FAIL: views ranking ${RANK_VIEWS_CODE}" >&2; exit 1; }
grep -q '"sort":"views"' "${TMP_DIR}/rank_views.json"

RANK_BAD_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  'http://127.0.0.1:18186/api/v1/rankings?sort=unknown')"
[[ "${RANK_BAD_CODE}" == "400" ]] || {
  echo "FAIL: invalid ranking sort expected 400, got ${RANK_BAD_CODE}" >&2
  exit 1
}

PATCH_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/note_patch.json" -w '%{http_code}' \
  -X PATCH "http://127.0.0.1:18186/api/v1/notes/${NOTE_ID}" \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d '{"title":"Updated note"}')"
[[ "${PATCH_CODE}" == "200" ]] || { echo "FAIL: patch note ${PATCH_CODE}" >&2; exit 1; }
grep -q '"title":"Updated note"' "${TMP_DIR}/note_patch.json"
grep -q "\"media_ids\":\[${MEDIA_ID}\]" "${TMP_DIR}/note_patch.json"

REFERENCED_CODE="$(curl -sS --max-time 10 -o /dev/null -w '%{http_code}' \
  -X DELETE "http://127.0.0.1:18186/api/v1/images/${MEDIA_ID}" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${REFERENCED_CODE}" == "409" ]] || {
  echo "FAIL: referenced media delete expected 409, got ${REFERENCED_CODE}" >&2
  exit 1
}

SECOND_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/note2.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18186/api/v1/notes \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d '{"title":"Second note","content":"text only"}')"
[[ "${SECOND_CODE}" == "201" ]] || { echo "FAIL: create second note ${SECOND_CODE}" >&2; exit 1; }
SECOND_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/note2.json" | head -1)"

RANK_PAGE1_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/rank_page1.json" -w '%{http_code}' \
  'http://127.0.0.1:18186/api/v1/rankings?sort=likes&limit=1')"
[[ "${RANK_PAGE1_CODE}" == "200" ]] || {
  echo "FAIL: ranking page 1 ${RANK_PAGE1_CODE}" >&2
  exit 1
}
RANK_CURSOR="$(sed -n 's/.*"next_cursor":"\([^"]*\)".*/\1/p' "${TMP_DIR}/rank_page1.json" | head -1)"
[[ -n "${RANK_CURSOR}" ]] || { echo "FAIL: ranking page 1 did not return next_cursor" >&2; exit 1; }
RANK_PAGE1_ID="$(sed -n 's/.*"items":\[{"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/rank_page1.json" | head -1)"

RANK_PAGE2_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/rank_page2.json" -w '%{http_code}' \
  -G 'http://127.0.0.1:18186/api/v1/rankings' \
  --data-urlencode 'sort=likes' --data-urlencode 'limit=1' \
  --data-urlencode "cursor=${RANK_CURSOR}")"
[[ "${RANK_PAGE2_CODE}" == "200" ]] || {
  echo "FAIL: ranking page 2 ${RANK_PAGE2_CODE}" >&2
  exit 1
}
grep -q '"sort":"likes"' "${TMP_DIR}/rank_page2.json"
RANK_PAGE2_ID="$(sed -n 's/.*"items":\[{"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/rank_page2.json" | head -1)"
[[ -n "${RANK_PAGE1_ID}" && -n "${RANK_PAGE2_ID}" && "${RANK_PAGE1_ID}" != "${RANK_PAGE2_ID}" ]] || {
  echo "FAIL: ranking cursor repeated or missed the next note" >&2
  exit 1
}

RANK_BAD_CURSOR_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  'http://127.0.0.1:18186/api/v1/rankings?sort=likes&limit=1&cursor=bad')"
[[ "${RANK_BAD_CURSOR_CODE}" == "400" ]] || {
  echo "FAIL: invalid ranking cursor expected 400, got ${RANK_BAD_CURSOR_CODE}" >&2
  exit 1
}

LIST_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/list1.json" -w '%{http_code}' \
  "http://127.0.0.1:18186/api/v1/notes?limit=1")"
[[ "${LIST_CODE}" == "200" ]] || { echo "FAIL: list notes ${LIST_CODE}" >&2; exit 1; }
CURSOR="$(sed -n 's/.*"next_cursor":"\([^"]*\)".*/\1/p' "${TMP_DIR}/list1.json" | head -1)"
[[ -n "${CURSOR}" ]] || { echo "FAIL: expected next_cursor" >&2; exit 1; }
LIST2_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/list2.json" -w '%{http_code}' \
  -G "http://127.0.0.1:18186/api/v1/notes" --data-urlencode "limit=1" \
  --data-urlencode "cursor=${CURSOR}")"
[[ "${LIST2_CODE}" == "200" ]] || { echo "FAIL: list notes page2 ${LIST2_CODE}" >&2; exit 1; }

USER_LIST_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/user_list.json" -w '%{http_code}' \
  "http://127.0.0.1:18186/api/v1/users/${USER_ID}/notes")"
[[ "${USER_LIST_CODE}" == "200" ]] || { echo "FAIL: user notes ${USER_LIST_CODE}" >&2; exit 1; }

DELETE_NOTE_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X DELETE "http://127.0.0.1:18186/api/v1/notes/${NOTE_ID}" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${DELETE_NOTE_CODE}" == "200" ]] || { echo "FAIL: delete note ${DELETE_NOTE_CODE}" >&2; exit 1; }
AFTER_DELETE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18186/api/v1/notes/${NOTE_ID}")"
[[ "${AFTER_DELETE}" == "404" ]] || { echo "FAIL: deleted note expected 404, got ${AFTER_DELETE}" >&2; exit 1; }

DELETE_MEDIA_CODE="$(curl -sS --max-time 10 -o /dev/null -w '%{http_code}' \
  -X DELETE "http://127.0.0.1:18186/api/v1/images/${MEDIA_ID}" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${DELETE_MEDIA_CODE}" == "200" ]] || { echo "FAIL: media after note delete ${DELETE_MEDIA_CODE}" >&2; exit 1; }

# Clean up the second note as well.
curl -sS --max-time 5 -o /dev/null -X DELETE \
  "http://127.0.0.1:18186/api/v1/notes/${SECOND_ID}" \
  -H "Authorization: Bearer ${TOKEN}"

if grep -qF "${TOKEN}" "${LOG}"; then
  echo "FAIL: token leaked into the server log" >&2
  exit 1
fi

echo "PASS: create note with media, get+view_count, patch, cursor list, user list, ranking pagination, media-reference 409, note delete, media delete, log redaction"

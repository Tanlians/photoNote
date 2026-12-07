#!/usr/bin/env bash
# Phase 5 Interaction HTTP smoke test. Uses local MySQL/Redis.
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
mkdir -p "${TMP_DIR}/uploads"

cat >"${CONFIG}" <<EOF
server.port=18188
server.internal_port=18189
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
redis.key_prefix=imagenote:interaction-smoke:

storage.root=${TMP_DIR}/uploads
storage.public_base_url=http://127.0.0.1:18188/uploads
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
  if curl -fsS --max-time 1 "http://127.0.0.1:18188/healthz" >/dev/null 2>&1; then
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

USERNAME="int_smoke_$(date +%s)_$$"
PASSWORD="secret123"
curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X POST http://127.0.0.1:18188/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\",\"display_name\":\"Interaction Smoke\"}" \
  >"${TMP_DIR}/register.code"
[[ "$(cat "${TMP_DIR}/register.code")" == "201" ]] || {
  echo "FAIL: register $(cat "${TMP_DIR}/register.code")" >&2
  exit 1
}
curl -sS --max-time 5 -o "${TMP_DIR}/login.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18188/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\"}" \
  >"${TMP_DIR}/login.code"
[[ "$(cat "${TMP_DIR}/login.code")" == "200" ]] || {
  echo "FAIL: login $(cat "${TMP_DIR}/login.code")" >&2
  exit 1
}
TOKEN="$(sed -n 's/.*"token":"\([^"]*\)".*/\1/p' "${TMP_DIR}/login.json" | head -1)"
[[ -n "${TOKEN}" ]] || { echo "FAIL: missing token" >&2; exit 1; }

NOTE_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/note.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18188/api/v1/notes \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d '{"title":"Interaction note","content":"hello"}')"
[[ "${NOTE_CODE}" == "201" ]] || { echo "FAIL: create note ${NOTE_CODE}" >&2; exit 1; }
NOTE_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/note.json" | head -1)"
[[ -n "${NOTE_ID}" ]] || { echo "FAIL: missing note id" >&2; exit 1; }

COMMENT_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/comment.json" -w '%{http_code}' \
  -X POST "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/comments" \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d '{"content":"first comment"}')"
[[ "${COMMENT_CODE}" == "201" ]] || { echo "FAIL: add comment ${COMMENT_CODE}" >&2; cat "${TMP_DIR}/comment.json" >&2; exit 1; }
COMMENT_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/comment.json" | head -1)"

LIST_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/comments.json" -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/comments")"
[[ "${LIST_CODE}" == "200" ]] || { echo "FAIL: list comments ${LIST_CODE}" >&2; exit 1; }
grep -q '"content":"first comment"' "${TMP_DIR}/comments.json"

LIKE_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/like1.json" -w '%{http_code}' \
  -X PUT "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${LIKE_CODE}" == "200" ]] || { echo "FAIL: like ${LIKE_CODE}" >&2; exit 1; }
grep -q '"like_count":1' "${TMP_DIR}/like1.json"

LIKE_AGAIN="$(curl -sS --max-time 5 -o "${TMP_DIR}/like2.json" -w '%{http_code}' \
  -X PUT "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${LIKE_AGAIN}" == "200" ]] || { echo "FAIL: duplicate like ${LIKE_AGAIN}" >&2; exit 1; }
grep -q '"like_count":1' "${TMP_DIR}/like2.json"

SUMMARY_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/summary.json" -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/interactions")"
[[ "${SUMMARY_CODE}" == "200" ]] || { echo "FAIL: interaction summary ${SUMMARY_CODE}" >&2; exit 1; }
grep -q '"like_count":1' "${TMP_DIR}/summary.json"
grep -q '"comment_count":1' "${TMP_DIR}/summary.json"

LIKE_STATE_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/like_state.json" -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${LIKE_STATE_CODE}" == "200" ]] || { echo "FAIL: like state ${LIKE_STATE_CODE}" >&2; exit 1; }
grep -q '"liked":true' "${TMP_DIR}/like_state.json"
grep -q '"like_count":1' "${TMP_DIR}/like_state.json"

LIKE_STATE_UNAUTH="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like")"
[[ "${LIKE_STATE_UNAUTH}" == "401" ]] || { echo "FAIL: unauthenticated like state ${LIKE_STATE_UNAUTH}" >&2; exit 1; }

UNLIKE_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/unlike1.json" -w '%{http_code}' \
  -X DELETE "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${UNLIKE_CODE}" == "200" ]] || { echo "FAIL: unlike ${UNLIKE_CODE}" >&2; exit 1; }
grep -q '"like_count":0' "${TMP_DIR}/unlike1.json"

# Re-like and comment, then delete the note and verify cascade via API.
curl -sS --max-time 5 -o /dev/null -X PUT \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}"
SECOND_COMMENT_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X POST "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/comments" \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d '{"content":"before delete"}')"
[[ "${SECOND_COMMENT_CODE}" == "201" ]] || { echo "FAIL: second comment ${SECOND_COMMENT_CODE}" >&2; exit 1; }

DELETE_COMMENT_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X DELETE "http://127.0.0.1:18188/api/v1/comments/${COMMENT_ID}" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${DELETE_COMMENT_CODE}" == "200" ]] || { echo "FAIL: delete comment ${DELETE_COMMENT_CODE}" >&2; exit 1; }

curl -sS --max-time 5 -o /dev/null -X DELETE \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}" \
  -H "Authorization: Bearer ${TOKEN}"

COMMENTS_AFTER="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/comments")"
[[ "${COMMENTS_AFTER}" == "404" ]] || { echo "FAIL: comments after note delete ${COMMENTS_AFTER}" >&2; exit 1; }
LIKE_AFTER="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X PUT "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${LIKE_AFTER}" == "404" ]] || { echo "FAIL: like after note delete ${LIKE_AFTER}" >&2; exit 1; }
SUMMARY_AFTER="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/interactions")"
[[ "${SUMMARY_AFTER}" == "404" ]] || { echo "FAIL: summary after note delete ${SUMMARY_AFTER}" >&2; exit 1; }
LIKE_STATE_AFTER="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18188/api/v1/notes/${NOTE_ID}/like" \
  -H "Authorization: Bearer ${TOKEN}")"
[[ "${LIKE_STATE_AFTER}" == "404" ]] || { echo "FAIL: like state after note delete ${LIKE_STATE_AFTER}" >&2; exit 1; }

if grep -qF "${TOKEN}" "${LOG}"; then
  echo "FAIL: token leaked into the server log" >&2
  exit 1
fi

echo "PASS: comments add/list/delete, like state/summary, like idempotency, unlike idempotency, note-delete cascade, log redaction"

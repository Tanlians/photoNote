#!/usr/bin/env bash
# Phase 2 Identity HTTP smoke test. Uses the local MySQL/Redis test services
# and a temporary server/config; it does not print credentials.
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

MYSQL_HOST="${IMAGENOTE_TEST_MYSQL_HOST:-127.0.0.1}"
MYSQL_PORT="${IMAGENOTE_TEST_MYSQL_PORT:-3307}"
MYSQL_DB="${IMAGENOTE_TEST_MYSQL_DATABASE:-imagenote_test}"
MYSQL_USER="${IMAGENOTE_TEST_MYSQL_USER:-imagenote}"
REDIS_HOST="${IMAGENOTE_TEST_REDIS_HOST:-127.0.0.1}"
REDIS_PORT="${IMAGENOTE_TEST_REDIS_PORT:-6379}"

if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" ]]; then
  echo "FAIL: set IMAGENOTE_MYSQL_PASSWORD or provide .deps/mysql-data/test.env" >&2
  exit 1
fi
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
server.port=18182
server.internal_port=18183
server.num_threads=4
server.max_concurrency=200
server.idle_timeout_sec=30
server.max_body_size=1048576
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
redis.key_prefix=imagenote:smoke:

storage.root=${TMP_DIR}/uploads
storage.public_base_url=http://127.0.0.1:18182/uploads
storage.max_object_bytes=1048576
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
login.max_attempts=3
login.window_seconds=60
EOF

echo "Applying migrations..."
"${ROOT}/build/backend/tools/imagenote_migrate" \
  --config="${CONFIG}" --migrations_dir="${ROOT}/migrations" --command=up >/dev/null

"${ROOT}/build/backend/app/imagenote_server" \
  --config="${CONFIG}" --identity_config="${IDENTITY_CONFIG}" >"${LOG}" 2>&1 &
SERVER_PID=$!

ready=0
for _ in $(seq 1 80); do
  if curl -fsS --max-time 1 "http://127.0.0.1:18182/healthz" >/dev/null 2>&1; then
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

USERNAME="smoke_$(date +%s)_$$"
PASSWORD="secret123"
DISPLAY_NAME="Smoke User"

REGISTER_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/register.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\",\"display_name\":\"${DISPLAY_NAME}\"}")"
[[ "${REGISTER_CODE}" == "201" ]] || { echo "FAIL: register ${REGISTER_CODE}" >&2; cat "${TMP_DIR}/register.json" >&2; exit 1; }
grep -q '"code":0' "${TMP_DIR}/register.json"
USER_ID="$(sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' "${TMP_DIR}/register.json" | head -1)"
[[ -n "${USER_ID}" ]] || { echo "FAIL: register response has no id" >&2; exit 1; }

DUPLICATE_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/duplicate.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\",\"display_name\":\"duplicate\"}")"
[[ "${DUPLICATE_CODE}" == "409" ]] || { echo "FAIL: duplicate register ${DUPLICATE_CODE}" >&2; exit 1; }

RACE_USER="race_$(date +%s)_$$"
curl -sS --max-time 5 -o "${TMP_DIR}/race1.json" -w '%{http_code}\n' \
  -X POST http://127.0.0.1:18182/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${RACE_USER}\",\"password\":\"${PASSWORD}\",\"display_name\":\"race1\"}" \
  >"${TMP_DIR}/race1.code" &
RACE_PID1=$!
curl -sS --max-time 5 -o "${TMP_DIR}/race2.json" -w '%{http_code}\n' \
  -X POST http://127.0.0.1:18182/api/v1/user/register \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${RACE_USER}\",\"password\":\"${PASSWORD}\",\"display_name\":\"race2\"}" \
  >"${TMP_DIR}/race2.code" &
RACE_PID2=$!
wait "${RACE_PID1}" "${RACE_PID2}"
RACE_CODES="$(cat "${TMP_DIR}/race1.code" "${TMP_DIR}/race2.code" | sort | tr '\n' ' ')"
[[ "${RACE_CODES}" == "201 409 " ]] || {
  echo "FAIL: concurrent registration expected 201+409, got ${RACE_CODES}" >&2
  exit 1
}

WRONG_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"wrong-password\"}")"
[[ "${WRONG_CODE}" == "401" ]] || { echo "FAIL: wrong password ${WRONG_CODE}" >&2; exit 1; }

LOGIN_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/login.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\"}")"
[[ "${LOGIN_CODE}" == "200" ]] || { echo "FAIL: login ${LOGIN_CODE}" >&2; cat "${TMP_DIR}/login.json" >&2; exit 1; }
TOKEN="$(sed -n 's/.*"token":"\([^"]*\)".*/\1/p' "${TMP_DIR}/login.json" | head -1)"
[[ -n "${TOKEN}" ]] || { echo "FAIL: login response has no token" >&2; exit 1; }

ME_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/me.json" -w '%{http_code}' \
  http://127.0.0.1:18182/api/v1/user/me -H "Authorization: Bearer ${TOKEN}")"
[[ "${ME_CODE}" == "200" ]] || { echo "FAIL: me ${ME_CODE}" >&2; exit 1; }
grep -q "\"username\":\"${USERNAME}\"" "${TMP_DIR}/me.json"

PROFILE_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/profile.json" -w '%{http_code}' \
  -X PATCH http://127.0.0.1:18182/api/v1/user/profile \
  -H "Authorization: Bearer ${TOKEN}" -H 'Content-Type: application/json' \
  -d '{"display_name":"Smoke Updated","bio":"hello"}')"
[[ "${PROFILE_CODE}" == "200" ]] || { echo "FAIL: profile ${PROFILE_CODE}" >&2; exit 1; }
grep -q '"display_name":"Smoke Updated"' "${TMP_DIR}/profile.json"

PUBLIC_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/public.json" -w '%{http_code}' \
  "http://127.0.0.1:18182/api/v1/users/${USER_ID}")"
[[ "${PUBLIC_CODE}" == "200" ]] || { echo "FAIL: public user ${PUBLIC_CODE}" >&2; exit 1; }

LOGOUT_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/logout -H "Authorization: Bearer ${TOKEN}")"
[[ "${LOGOUT_CODE}" == "200" ]] || { echo "FAIL: logout ${LOGOUT_CODE}" >&2; exit 1; }

AFTER_LOGOUT="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  http://127.0.0.1:18182/api/v1/user/me -H "Authorization: Bearer ${TOKEN}")"
[[ "${AFTER_LOGOUT}" == "401" ]] || { echo "FAIL: token still valid after logout (${AFTER_LOGOUT})" >&2; exit 1; }

# Login rate limit: three failed attempts are allowed, the fourth is 429 and
# blocks even the correct password until the window expires.
for _ in 1 2 3; do
  LIMITED_CODE="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
    -X POST http://127.0.0.1:18182/api/v1/user/login \
    -H 'Content-Type: application/json' \
    -d "{\"username\":\"${USERNAME}\",\"password\":\"wrong-password\"}")"
  [[ "${LIMITED_CODE}" == "401" ]] || { echo "FAIL: rate-limit warmup ${LIMITED_CODE}" >&2; exit 1; }
done
BLOCKED_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/blocked.json" -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"wrong-password\"}")"
[[ "${BLOCKED_CODE}" == "429" ]] || { echo "FAIL: expected 429, got ${BLOCKED_CODE}" >&2; cat "${TMP_DIR}/blocked.json" >&2; exit 1; }
BLOCKED_CORRECT="$(curl -sS --max-time 5 -o /dev/null -w '%{http_code}' \
  -X POST http://127.0.0.1:18182/api/v1/user/login \
  -H 'Content-Type: application/json' \
  -d "{\"username\":\"${USERNAME}\",\"password\":\"${PASSWORD}\"}")"
[[ "${BLOCKED_CORRECT}" == "429" ]] || { echo "FAIL: rate limit did not block valid credentials ${BLOCKED_CORRECT}" >&2; exit 1; }

if grep -qF "${PASSWORD}" "${LOG}"; then
  echo "FAIL: password leaked into the server log" >&2
  exit 1
fi
if grep -qF "${TOKEN}" "${LOG}"; then
  echo "FAIL: token leaked into the server log" >&2
  exit 1
fi

echo "PASS: register, duplicate, concurrent duplicate, wrong login, login, me, public user, profile, logout, token revocation, login rate limiting, log redaction"

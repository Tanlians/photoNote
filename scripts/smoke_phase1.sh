#!/usr/bin/env bash
# Phase 1 HTTP smoke test. Dependencies are intentionally unreachable so the
# readiness endpoint must degrade cleanly; liveness must still work.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
source "${ROOT}/env.sh"

SERVER="${ROOT}/build/backend/app/imagenote_server"
if [[ ! -x "${SERVER}" ]]; then
  echo "FAIL: ${SERVER} has not been built" >&2
  exit 1
fi

TMP_DIR="$(mktemp -d)"
PID=""
cleanup() {
  if [[ -n "${PID}" ]] && kill -0 "${PID}" 2>/dev/null; then
    kill -TERM "${PID}" 2>/dev/null || true
    for _ in $(seq 1 50); do
      kill -0 "${PID}" 2>/dev/null || break
      sleep 0.2
    done
    kill -KILL "${PID}" 2>/dev/null || true
    wait "${PID}" 2>/dev/null || true
  fi
  rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

fail() {
  echo "FAIL: $*" >&2
  exit 1
}

CONFIG="${TMP_DIR}/imagenote.conf"
LOG="${TMP_DIR}/server.log"
cat >"${CONFIG}" <<EOF
server.port=18082
server.internal_port=18083
server.num_threads=2
server.max_concurrency=100
server.idle_timeout_sec=30
server.max_body_size=1048576
server.pid_file=

mysql.host=127.0.0.1
mysql.port=13306
mysql.database=imagenote
mysql.user=imagenote
mysql.connection_type=pooled
mysql.timeout_ms=300
mysql.connect_timeout_ms=300
mysql.charset=utf8mb4_general_ci

redis.host=127.0.0.1
redis.port=16379
redis.timeout_ms=200
redis.connect_timeout_ms=200
redis.key_prefix=imagenote:smoke:

storage.root=${TMP_DIR}/uploads
storage.public_base_url=http://127.0.0.1:18082/uploads
storage.max_object_bytes=1048576
storage.worker_threads=2
storage.queue_capacity=32

log.level=info
log.sink=stderr
EOF

unset IMAGENOTE_REDIS_PASSWORD
export IMAGENOTE_MYSQL_PASSWORD=smoke-secret
"${SERVER}" --config="${CONFIG}" >"${LOG}" 2>&1 &
PID=$!

ready=0
for _ in $(seq 1 50); do
  if curl -fsS --max-time 2 "http://127.0.0.1:18082/healthz" >/dev/null 2>&1; then
    ready=1
    break
  fi
  sleep 0.2
done
if [[ "${ready}" != "1" ]]; then
  cat "${LOG}" >&2 || true
  fail "server did not become ready"
fi

HEALTH_HEADERS="${TMP_DIR}/health.headers"
HEALTH_BODY="${TMP_DIR}/health.json"
curl -fsS --max-time 2 -D "${HEALTH_HEADERS}" -H "X-Request-ID: smoke-test-id" \
  "http://127.0.0.1:18082/healthz" -o "${HEALTH_BODY}"
grep -q '"code":0' "${HEALTH_BODY}" || fail "healthz did not return code 0"
grep -q '"request_id":"smoke-test-id"' "${HEALTH_BODY}" || fail "healthz did not echo request id"
grep -qi '^x-request-id: smoke-test-id' "${HEALTH_HEADERS}" || fail "response request id header missing"

GENERATED_BODY="${TMP_DIR}/generated.json"
curl -fsS --max-time 2 "http://127.0.0.1:18082/healthz" -o "${GENERATED_BODY}"
grep -Eq '"request_id":"[0-9a-f]{32}"' "${GENERATED_BODY}" || fail "generated request id is not 32 hex"

READY_CODE="$(curl -sS --max-time 5 -o "${TMP_DIR}/ready.json" -w '%{http_code}' \
  "http://127.0.0.1:18082/readyz")"
[[ "${READY_CODE}" == "503" ]] || fail "readyz expected 503, got ${READY_CODE}"
grep -q '"status":"degraded"' "${TMP_DIR}/ready.json" || fail "readyz body is not degraded"
grep -q 'secret' "${TMP_DIR}/ready.json" && fail "readyz leaked internal detail" || true

NOT_FOUND_CODE="$(curl -sS --max-time 2 -o "${TMP_DIR}/notfound.json" -w '%{http_code}' \
  "http://127.0.0.1:18082/nope")"
[[ "${NOT_FOUND_CODE}" == "404" ]] || fail "unknown path expected 404, got ${NOT_FOUND_CODE}"
grep -q '"code":1004' "${TMP_DIR}/notfound.json" || fail "404 envelope missing"

METHOD_CODE="$(curl -sS --max-time 2 -o "${TMP_DIR}/method.json" -D "${TMP_DIR}/method.headers" \
  -w '%{http_code}' -X POST "http://127.0.0.1:18082/healthz")"
[[ "${METHOD_CODE}" == "405" ]] || fail "POST healthz expected 405, got ${METHOD_CODE}"
grep -qi '^allow: GET' "${TMP_DIR}/method.headers" || fail "405 Allow header missing"
grep -q '"code":1001' "${TMP_DIR}/method.json" || fail "405 envelope missing"

MAIN_STATUS="$(curl -sS --max-time 2 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18082/status")"
[[ "${MAIN_STATUS}" == "404" ]] || fail "main /status expected 404, got ${MAIN_STATUS}"

INTERNAL_STATUS="$(curl -sS --max-time 2 -o /dev/null -w '%{http_code}' \
  "http://127.0.0.1:18083/status")"
[[ "${INTERNAL_STATUS}" == "200" ]] || fail "internal /status expected 200, got ${INTERNAL_STATUS}"

if grep -q 'smoke-secret' "${LOG}"; then
  fail "server log leaked the configured password"
fi

kill -TERM "${PID}"
for _ in $(seq 1 50); do
  if ! kill -0 "${PID}" 2>/dev/null; then
    break
  fi
  sleep 0.2
done
if kill -0 "${PID}" 2>/dev/null; then
  fail "server did not exit after SIGTERM"
fi
wait "${PID}" 2>/dev/null || true
PID=""

echo "PASS: phase 1 health, readiness, request id, 404/405, internal port and shutdown"

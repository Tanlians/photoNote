#!/usr/bin/env bash
# Collect a point-in-time operational snapshot for local diagnostics and for
# attaching to incident notes. It does not replace Prometheus/Grafana.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
CONFIG="${ROOT}/config/imagenote.conf"
API_BASE="${IMAGENOTE_API_BASE:-http://127.0.0.1:8080}"
INTERNAL_BASE="${IMAGENOTE_INTERNAL_BASE:-http://127.0.0.1:8081}"

usage() {
  cat <<'EOF'
Usage: scripts/health_snapshot.sh

Prints liveness/readiness, bRPC internal status, MySQL/Redis health counters,
disk/memory/load and connection summaries. Exit status is 1 when healthz or
readyz is not HTTP 200.
EOF
}

if [[ $# -gt 0 ]]; then
  case "$1" in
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

echo "=== ImageNote health snapshot $(date -u +%Y-%m-%dT%H:%M:%SZ) host=$(hostname) ==="
healthy=true
for endpoint in healthz readyz; do
  code="$(curl -sS --max-time 3 -o "/tmp/imagenote-${endpoint}.json" -w '%{http_code}' "${API_BASE}/${endpoint}" 2>/dev/null || echo 000)"
  echo "${endpoint}: HTTP ${code} $(cat "/tmp/imagenote-${endpoint}.json" 2>/dev/null || true)"
  if [[ "${code}" != "200" ]]; then
    healthy=false
  fi
done
rm -f /tmp/imagenote-healthz.json /tmp/imagenote-readyz.json

echo
echo "=== bRPC internal status (${INTERNAL_BASE}/status) ==="
if curl -sS --max-time 2 "${INTERNAL_BASE}/status" >/tmp/imagenote-brpc-status 2>/dev/null; then
  sed -n '1,50p' /tmp/imagenote-brpc-status
else
  echo "unavailable"
fi
rm -f /tmp/imagenote-brpc-status

echo
echo "=== system ==="
uptime
free -m | sed -n '1,2p'
df -h "${ROOT}" | tail -1
ss -s 2>/dev/null | sed -n '1,6p' || true

echo
echo "=== MySQL ==="
if [[ -f "${ROOT}/.deps/mysql-data/test.env" ]]; then
  # shellcheck source=/dev/null
  source "${ROOT}/.deps/mysql-data/test.env"
fi
if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" && -n "${IMAGENOTE_TEST_MYSQL_PASSWORD:-}" ]]; then
  IMAGENOTE_MYSQL_PASSWORD="${IMAGENOTE_TEST_MYSQL_PASSWORD}"
fi
MYSQL_BIN=""
for candidate in mysql "${ROOT}/.deps/root/usr/bin/mysql"; do
  if command -v "${candidate}" >/dev/null 2>&1 || [[ -x "${candidate}" ]]; then
    MYSQL_BIN="${candidate}"
    break
  fi
done
if [[ -n "${MYSQL_BIN}" && -n "${IMAGENOTE_MYSQL_PASSWORD:-}" ]]; then
  DB_HOST="${IMAGENOTE_MYSQL_HOST:-$(config_value mysql.host 127.0.0.1)}"
  DB_PORT="${IMAGENOTE_MYSQL_PORT:-$(config_value mysql.port 3306)}"
  DB_NAME="${IMAGENOTE_MYSQL_DATABASE:-$(config_value mysql.database imagenote)}"
  DB_USER="${IMAGENOTE_MYSQL_USER:-$(config_value mysql.user imagenote)}"
  MYSQL_PWD="${IMAGENOTE_MYSQL_PASSWORD}" "${MYSQL_BIN}" --protocol=tcp \
    -h "${DB_HOST}" -P "${DB_PORT}" -u "${DB_USER}" "${DB_NAME}" -e \
    "SHOW GLOBAL STATUS WHERE Variable_name IN ('Threads_connected','Threads_running','Queries','Slow_queries','Innodb_buffer_pool_read_requests','Innodb_buffer_pool_reads','Innodb_row_lock_waits'); SHOW VARIABLES LIKE 'max_connections'; SELECT COUNT(*) AS processlist_count FROM information_schema.processlist;" \
    2>/dev/null || echo "MySQL query failed"
else
  echo "MySQL client or password unavailable; skipped"
fi

echo
echo "=== Redis ==="
REDIS_HOST="${IMAGENOTE_REDIS_HOST:-$(config_value redis.host 127.0.0.1)}"
REDIS_PORT="${IMAGENOTE_REDIS_PORT:-$(config_value redis.port 6379)}"
if command -v redis-cli >/dev/null 2>&1; then
  redis-cli -h "${REDIS_HOST}" -p "${REDIS_PORT}" INFO 2>/dev/null | grep -E \
    '^(used_memory_human|connected_clients|blocked_clients|instantaneous_ops_per_sec|keyspace_hits|keyspace_misses|evicted_keys|rejected_connections):' || echo "Redis INFO failed"
  echo -n "dbsize: "
  redis-cli -h "${REDIS_HOST}" -p "${REDIS_PORT}" DBSIZE 2>/dev/null || echo unavailable
else
  echo "redis-cli unavailable; skipped"
fi

echo
echo "=== Nginx stub status ==="
if curl -sS --max-time 2 http://127.0.0.1/nginx_status 2>/dev/null; then
  :
else
  echo "unavailable (Nginx is optional in local development)"
fi

echo
echo "=== recent backend log ==="
if [[ -f "${ROOT}/var/log/imagenote/backend.log" ]]; then
  tail -n 8 "${ROOT}/var/log/imagenote/backend.log"
else
  echo "no ${ROOT}/var/log/imagenote/backend.log"
fi

if [[ "${healthy}" != "true" ]]; then
  exit 1
fi

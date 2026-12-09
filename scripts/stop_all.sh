#!/usr/bin/env bash
# Stop the local ImageNote development stack started by scripts/start_all.sh.
#
# Stops the Vite frontend and bRPC backend first, then MySQL and Redis. Use
# --keep-deps to leave MySQL and Redis running (for example when they are shared
# with other local projects).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

STATE_DIR="${ROOT}/var/run/imagenote"
MYSQL_DATA="${ROOT}/.deps/mysql-data"
MYSQL_PID_FILE="${MYSQL_DATA}/mysqld.pid"
KEEP_DEPS=false

usage() {
  cat <<'EOF'
Usage: scripts/stop_all.sh [--keep-deps]

Stops the Vite frontend, local Nginx (if started), the bRPC backend, MySQL
(127.0.0.1:3307) and Redis (127.0.0.1:6379). Safe to run when some or all
services are already stopped. A Redis instance controlled by
redis-server.service cannot be stopped without sudo and is left running with an
explicit message.

Options:
  --keep-deps   Leave MySQL and Redis running
  -h, --help    Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --keep-deps)
      KEEP_DEPS=true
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

port_open() {
  (exec 3<>"/dev/tcp/127.0.0.1/$1") 2>/dev/null
}

stop_pid_file() {
  local name="$1"
  local file="$2"
  local timeout_tenths="${3:-100}"
  local expected="${4:-}"

  if [[ ! -f "${file}" ]]; then
    echo "${name}: not tracked (no PID file)"
    return 0
  fi

  local pid
  pid="$(cat "${file}" 2>/dev/null || true)"
  if [[ ! "${pid}" =~ ^[0-9]+$ ]] || ! kill -0 "${pid}" 2>/dev/null; then
    echo "${name}: not running (stale PID file)"
    rm -f "${file}"
    return 0
  fi

  if [[ -n "${expected}" ]]; then
    local cmdline
    cmdline="$(ps -p "${pid}" -o args= 2>/dev/null || true)"
    if [[ "${cmdline}" != *"${expected}"* ]]; then
      echo "${name}: PID ${pid} does not match '${expected}'; not killing an untracked process" >&2
      rm -f "${file}"
      return 1
    fi
  fi

  echo "stopping ${name} (pid ${pid})..."
  kill -TERM "${pid}" 2>/dev/null || true
  local i
  for ((i = 0; i < timeout_tenths; ++i)); do
    if ! kill -0 "${pid}" 2>/dev/null; then
      rm -f "${file}"
      echo "${name}: stopped"
      return 0
    fi
    sleep 0.1
  done

  echo "${name}: still running after SIGTERM, sending SIGKILL"
  kill -KILL "${pid}" 2>/dev/null || true
  for ((i = 0; i < 20; ++i)); do
    if ! kill -0 "${pid}" 2>/dev/null; then
      rm -f "${file}"
      echo "${name}: stopped"
      return 0
    fi
    sleep 0.1
  done

  echo "error: could not stop ${name} (pid ${pid})" >&2
  return 1
}

stop_redis() {
  if ! port_open 6379; then
    echo "Redis: not running"
    rm -f "${STATE_DIR}/redis.pid"
    return 0
  fi

  # Redis started by start_all has a PID file we own.
  if [[ -f "${STATE_DIR}/redis.pid" ]]; then
    local tracked_pid
    tracked_pid="$(cat "${STATE_DIR}/redis.pid" 2>/dev/null || true)"
    if [[ "${tracked_pid}" =~ ^[0-9]+$ ]] && kill -0 "${tracked_pid}" 2>/dev/null; then
      stop_pid_file "Redis" "${STATE_DIR}/redis.pid" 100 "redis-server"
      return $?
    fi
    rm -f "${STATE_DIR}/redis.pid"
  fi

  # A systemd unit will restart Redis right after SHUTDOWN; do not fake success.
  if command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet redis-server 2>/dev/null; then
    echo "Redis: managed by systemd; left running"
    echo "       stop it with: sudo systemctl stop redis-server"
    return 2
  fi

  echo "stopping Redis (127.0.0.1:6379)..."
  if command -v redis-cli >/dev/null 2>&1; then
    redis-cli -h 127.0.0.1 -p 6379 shutdown >/dev/null 2>&1 || true
  fi

  local i
  for ((i = 0; i < 100; ++i)); do
    if ! port_open 6379; then
      # Give a supervising service a moment to respawn it.
      sleep 1
      if port_open 6379; then
        echo "error: Redis restarted automatically; it is managed outside this script" >&2
        return 1
      fi
      rm -f "${STATE_DIR}/redis.pid"
      echo "Redis: stopped"
      return 0
    fi
    sleep 0.1
  done

  echo "error: Redis is still listening on 127.0.0.1:6379" >&2
  return 1
}

stop_mysql() {
  if ! port_open 3307; then
    echo "MySQL: not running"
    return 0
  fi

  if [[ ! -f "${MYSQL_PID_FILE}" ]]; then
    echo "error: MySQL is listening on 127.0.0.1:3307 but ${MYSQL_PID_FILE} is missing" >&2
    return 1
  fi

  local pid
  pid="$(cat "${MYSQL_PID_FILE}" 2>/dev/null || true)"
  if [[ ! "${pid}" =~ ^[0-9]+$ ]] || ! kill -0 "${pid}" 2>/dev/null; then
    echo "error: MySQL PID file is stale but port 3307 is in use" >&2
    return 1
  fi

  echo "stopping MySQL (pid ${pid})..."
  kill -TERM "${pid}" 2>/dev/null || true
  local i
  for ((i = 0; i < 600; ++i)); do
    if ! port_open 3307; then
      echo "MySQL: stopped"
      return 0
    fi
    sleep 0.1
  done

  echo "error: MySQL did not stop within 60 seconds; not sending SIGKILL" >&2
  return 1
}

failed=0
redis_external=false
if [[ -x "${ROOT}/scripts/stop_nginx.sh" ]]; then
  "${ROOT}/scripts/stop_nginx.sh" || true
fi
stop_pid_file "Frontend" "${STATE_DIR}/frontend.pid" 100 "vite" || failed=1
stop_pid_file "Backend" "${STATE_DIR}/backend.pid" 100 "imagenote_server" || failed=1

if [[ "${KEEP_DEPS}" == "true" ]]; then
  echo "keeping MySQL and Redis running (--keep-deps)"
else
  redis_status=0
  stop_redis || redis_status=$?
  if [[ "${redis_status}" -eq 2 ]]; then
    redis_external=true
  elif [[ "${redis_status}" -ne 0 ]]; then
    failed=1
  fi
  stop_mysql || failed=1
fi

if port_open 5173; then
  echo "warning: port 5173 is still in use by an untracked process" >&2
fi
if port_open 8080; then
  echo "warning: port 8080 is still in use by an untracked process" >&2
fi

if [[ "${failed}" -ne 0 ]]; then
  echo "some services could not be stopped" >&2
  exit 1
fi

if [[ "${redis_external}" == "true" ]]; then
  echo "application services stopped; systemd Redis is still running"
  exit 0
fi

echo "all requested services are stopped"

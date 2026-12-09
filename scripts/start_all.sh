#!/usr/bin/env bash
# One-command local development stack for ImageNote.
#
# Starts, in order:
#   1. local MySQL on 127.0.0.1:3307 (skipped when already listening)
#   2. local Redis on 127.0.0.1:6379 (skipped when already listening)
#   3. the bRPC backend from config/imagenote.conf
#   4. the Vite dev server for frontend/
#
# PID files and logs live under the gitignored var/ directory. Stop everything
# with scripts/stop_all.sh.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

STATE_DIR="${ROOT}/var/run/imagenote"
LOG_DIR="${ROOT}/var/log/imagenote"
MYSQL_DATA="${ROOT}/.deps/mysql-data"
MYSQLD="${ROOT}/.deps/root/usr/sbin/mysqld"
CONFIG="${ROOT}/config/imagenote.conf"
BACKEND_BIN="${ROOT}/build/backend/app/imagenote_server"
FRONTEND_DIR="${ROOT}/frontend"
FRONTEND_HOST="${IMAGENOTE_FRONTEND_HOST:-0.0.0.0}"
FRONTEND_PORT="${IMAGENOTE_FRONTEND_PORT:-5173}"
BACKEND_PORT=8080
WITH_NGINX=false
NGINX_ONLY=false

usage() {
  cat <<'EOF'
Usage: scripts/start_all.sh [--host <address>] [--with-nginx | --nginx-only]

Starts MySQL, Redis, the bRPC backend and the Vite dev server, skipping any
service that is already listening. The frontend listens on 0.0.0.0 by default
so it can be opened from another machine on the LAN.

Options:
  --host <address>  Vite bind address (default: 0.0.0.0, env IMAGENOTE_FRONTEND_HOST)
  --with-nginx      Also build frontend/dist and start local Nginx on :8088
  --nginx-only      Start Nginx on :8088 instead of Vite (only public web entry)
  -h, --help        Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --host)
      [[ $# -ge 2 ]] || {
        echo "error: --host requires an address" >&2
        exit 2
      }
      FRONTEND_HOST="$2"
      shift 2
      ;;
    --with-nginx)
      WITH_NGINX=true
      shift
      ;;
    --nginx-only)
      NGINX_ONLY=true
      WITH_NGINX=true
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

mkdir -p "${STATE_DIR}" "${LOG_DIR}"
cd "${ROOT}"

# shellcheck source=/dev/null
source "${ROOT}/env.sh"

for dependency in curl node npm; do
  if ! command -v "${dependency}" >/dev/null 2>&1; then
    echo "error: ${dependency} is required" >&2
    exit 1
  fi
done

port_open() {
  (exec 3<>"/dev/tcp/127.0.0.1/$1") 2>/dev/null
}

wait_for_port() {
  local port="$1"
  local attempts="${2:-100}"
  local i
  for ((i = 0; i < attempts; ++i)); do
    if port_open "${port}"; then
      return 0
    fi
    sleep 0.2
  done
  return 1
}

wait_for_http() {
  local url="$1"
  local attempts="${2:-150}"
  local i
  for ((i = 0; i < attempts; ++i)); do
    if curl -fsS --max-time 1 "${url}" >/dev/null 2>&1; then
      return 0
    fi
    sleep 0.2
  done
  return 1
}

pid_is_running() {
  local file="$1"
  [[ -f "${file}" ]] || return 1
  local pid
  pid="$(cat "${file}" 2>/dev/null || true)"
  [[ "${pid}" =~ ^[0-9]+$ ]] && kill -0 "${pid}" 2>/dev/null
}

# Load the local MySQL test password without printing it.
if [[ -f "${MYSQL_DATA}/test.env" ]]; then
  # shellcheck source=/dev/null
  source "${MYSQL_DATA}/test.env"
fi
if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" && -n "${IMAGENOTE_TEST_MYSQL_PASSWORD:-}" ]]; then
  export IMAGENOTE_MYSQL_PASSWORD="${IMAGENOTE_TEST_MYSQL_PASSWORD}"
fi
if [[ -z "${IMAGENOTE_MYSQL_PASSWORD:-}" ]]; then
  echo "error: IMAGENOTE_MYSQL_PASSWORD is not set and .deps/mysql-data/test.env is unavailable" >&2
  exit 1
fi

if [[ ! -f "${CONFIG}" ]]; then
  echo "creating ${CONFIG} from the example"
  cp "${ROOT}/config/imagenote.conf.example" "${CONFIG}"
fi

BACKEND_PORT="$(sed -n 's/^server.port=//p' "${CONFIG}" | tail -n 1)"
BACKEND_PORT="${BACKEND_PORT:-8080}"

needs_backend_build() {
  if [[ ! -x "${BACKEND_BIN}" ]]; then
    return 0
  fi
  [[ -n "$(find "${ROOT}/backend" "${ROOT}/CMakeLists.txt" "${ROOT}/cmake" \
    -newer "${BACKEND_BIN}" -print -quit 2>/dev/null)" ]]
}

if needs_backend_build; then
  echo "building backend (binary missing or sources newer than the binary)..."
  "${ROOT}/scripts/build.sh"
fi

if [[ ! -d "${FRONTEND_DIR}/node_modules/vite" ]]; then
  echo "installing frontend dependencies..."
  (cd "${FRONTEND_DIR}" && npm install)
fi

start_mysql() {
  if port_open 3307; then
    echo "MySQL already running on 127.0.0.1:3307"
    return 0
  fi
  if [[ ! -x "${MYSQLD}" ]]; then
    echo "error: local mysqld not found at ${MYSQLD}" >&2
    return 1
  fi

  echo "starting MySQL on 127.0.0.1:3307..."
  if [[ -f "${MYSQL_DATA}/mysqld.pid" ]]; then
    local old_pid
    old_pid="$(cat "${MYSQL_DATA}/mysqld.pid" 2>/dev/null || true)"
    if [[ ! "${old_pid}" =~ ^[0-9]+$ ]] || ! kill -0 "${old_pid}" 2>/dev/null; then
      rm -f "${MYSQL_DATA}/mysqld.pid"
    fi
  fi

  LD_LIBRARY_PATH="${ROOT}/.deps/prefix/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
    "${MYSQLD}" \
    --no-defaults --daemonize --user="$(id -un)" \
    --basedir="${ROOT}/.deps/root/usr" --datadir="${MYSQL_DATA}" \
    --port=3307 --bind-address=127.0.0.1 \
    --socket="${MYSQL_DATA}/mysql.sock" --pid-file="${MYSQL_DATA}/mysqld.pid" \
    --log-error="${MYSQL_DATA}/error.log" --mysqlx=0 \
    --secure-file-priv="${MYSQL_DATA}" \
    >>"${LOG_DIR}/mysql-start.log" 2>&1

  if ! wait_for_port 3307 200; then
    echo "error: MySQL did not become ready; see ${MYSQL_DATA}/error.log" >&2
    tail -n 20 "${MYSQL_DATA}/error.log" >&2 || true
    return 1
  fi
  echo "MySQL is ready"
}

start_redis() {
  if port_open 6379; then
    if command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet redis-server 2>/dev/null; then
      echo "Redis already running on 127.0.0.1:6379 (systemd-managed; stop_all cannot stop it without sudo)"
    else
      echo "Redis already running on 127.0.0.1:6379"
    fi
    return 0
  fi
  if ! command -v redis-server >/dev/null 2>&1; then
    echo "error: redis-server is not installed or not on PATH" >&2
    return 1
  fi

  echo "starting Redis on 127.0.0.1:6379..."
  mkdir -p "${ROOT}/var/lib/redis"
  redis-server \
    --bind 127.0.0.1 --port 6379 --daemonize yes \
    --pidfile "${STATE_DIR}/redis.pid" \
    --logfile "${LOG_DIR}/redis.log" \
    --dir "${ROOT}/var/lib/redis"

  if ! wait_for_port 6379 100; then
    echo "error: Redis did not become ready; see ${LOG_DIR}/redis.log" >&2
    tail -n 20 "${LOG_DIR}/redis.log" >&2 || true
    return 1
  fi
  echo "Redis is ready"
}

start_backend() {
  if pid_is_running "${STATE_DIR}/backend.pid"; then
    echo "backend already running (pid $(cat "${STATE_DIR}/backend.pid"))"
    return 0
  fi
  rm -f "${STATE_DIR}/backend.pid"
  if port_open "${BACKEND_PORT}"; then
    echo "backend port ${BACKEND_PORT} is already in use by an untracked process; not starting another backend"
    return 0
  fi

  echo "starting backend on 127.0.0.1:${BACKEND_PORT}..."
  (
    cd "${ROOT}"
    nohup "${BACKEND_BIN}" --config="${CONFIG}" \
      >"${LOG_DIR}/backend.log" 2>&1 &
    echo $! >"${STATE_DIR}/backend.pid"
  )

  if ! wait_for_http "http://127.0.0.1:${BACKEND_PORT}/healthz" 200; then
    echo "error: backend did not become healthy; see ${LOG_DIR}/backend.log" >&2
    tail -n 30 "${LOG_DIR}/backend.log" >&2 || true
    rm -f "${STATE_DIR}/backend.pid"
    return 1
  fi
  echo "backend is ready"
}

start_frontend() {
  if pid_is_running "${STATE_DIR}/frontend.pid"; then
    echo "frontend already running (pid $(cat "${STATE_DIR}/frontend.pid"))"
    return 0
  fi
  rm -f "${STATE_DIR}/frontend.pid"
  if port_open "${FRONTEND_PORT}"; then
    echo "frontend port ${FRONTEND_PORT} is already in use by an untracked process; not starting another Vite server"
    return 0
  fi

  echo "starting frontend on ${FRONTEND_HOST}:${FRONTEND_PORT}..."
  (
    cd "${FRONTEND_DIR}"
    nohup node ./node_modules/vite/bin/vite.js \
      --host "${FRONTEND_HOST}" --port "${FRONTEND_PORT}" --strictPort \
      >"${LOG_DIR}/frontend.log" 2>&1 &
    echo $! >"${STATE_DIR}/frontend.pid"
  )

  if ! wait_for_http "http://127.0.0.1:${FRONTEND_PORT}/" 200; then
    echo "error: frontend did not become ready; see ${LOG_DIR}/frontend.log" >&2
    tail -n 30 "${LOG_DIR}/frontend.log" >&2 || true
    if [[ -f "${STATE_DIR}/frontend.pid" ]]; then
      local pid
      pid="$(cat "${STATE_DIR}/frontend.pid" 2>/dev/null || true)"
      if [[ "${pid}" =~ ^[0-9]+$ ]]; then
        kill -TERM "${pid}" 2>/dev/null || true
      fi
    fi
    rm -f "${STATE_DIR}/frontend.pid"
    return 1
  fi
  echo "frontend is ready"
}

start_mysql
start_redis
start_backend
if [[ "${NGINX_ONLY}" != "true" ]]; then
  start_frontend
elif port_open "${FRONTEND_PORT}"; then
  echo "warning: Vite is still running on port ${FRONTEND_PORT}; stop it first if 5173 must not be exposed" >&2
fi
if [[ "${WITH_NGINX}" == "true" ]]; then
  "${ROOT}/scripts/start_nginx.sh"
fi

PUBLIC_URL="$(sed -n 's/^storage.public_base_url=//p' "${CONFIG}" | tail -n 1)"
LAN_IP="$(hostname -I 2>/dev/null | awk '{print $1}')"

echo
echo "ImageNote is running:"
if [[ "${NGINX_ONLY}" != "true" ]]; then
  echo "  Web (local): http://127.0.0.1:${FRONTEND_PORT}"
  if [[ "${FRONTEND_HOST}" == "0.0.0.0" && -n "${LAN_IP}" ]]; then
    echo "  Web (LAN):   http://${LAN_IP}:${FRONTEND_PORT}"
  fi
else
  echo "  Web:         http://127.0.0.1:8088 (Nginx only)"
fi
echo "  API:         http://127.0.0.1:${BACKEND_PORT}"
echo "  MySQL:       127.0.0.1:3307"
echo "  Redis:       127.0.0.1:6379"
if [[ "${NGINX_ONLY}" == "true" ]]; then
  echo "  Images:      same-origin /uploads via Nginx"
elif [[ -n "${PUBLIC_URL}" ]]; then
  echo "  Image base:  ${PUBLIC_URL}"
fi
echo "  Logs:        ${LOG_DIR}"
echo "  Stop:        ./scripts/stop_all.sh"

if [[ "${NGINX_ONLY}" != "true" && "${FRONTEND_HOST}" == "0.0.0.0" && -n "${PUBLIC_URL}" ]]; then
  if [[ "${PUBLIC_URL}" == *"127.0.0.1"* || "${PUBLIC_URL}" == *"localhost"* ]]; then
    echo
    echo "warning: storage.public_base_url uses localhost, so images will not load" >&2
    echo "         from another machine. Point it at the LAN address and restart." >&2
  fi
fi

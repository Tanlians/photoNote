#!/usr/bin/env bash
# Stop the project-local Nginx started by scripts/start_nginx.sh.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
PID_FILE="${ROOT}/var/run/imagenote/nginx.pid"

if [[ ! -f "${PID_FILE}" ]]; then
  echo "Nginx: not tracked (no PID file)"
  exit 0
fi

pid="$(cat "${PID_FILE}" 2>/dev/null || true)"
if [[ ! "${pid}" =~ ^[0-9]+$ ]] || ! kill -0 "${pid}" 2>/dev/null; then
  echo "Nginx: not running (stale PID file)"
  rm -f "${PID_FILE}"
  exit 0
fi

cmdline="$(ps -p "${pid}" -o args= 2>/dev/null || true)"
if [[ "${cmdline}" != *nginx* ]]; then
  echo "Nginx: PID ${pid} does not look like nginx; refusing to kill it" >&2
  rm -f "${PID_FILE}"
  exit 1
fi

echo "stopping Nginx (pid ${pid})..."
kill -TERM "${pid}" 2>/dev/null || true
for _ in $(seq 1 100); do
  if ! kill -0 "${pid}" 2>/dev/null; then
    rm -f "${PID_FILE}"
    echo "Nginx: stopped"
    exit 0
  fi
  sleep 0.1
done

echo "error: Nginx did not stop within 10 seconds" >&2
exit 1

#!/usr/bin/env bash
# Start a project-local Nginx front for ImageNote without sudo.
#
# Nginx serves frontend/dist, proxies /api and health endpoints to bRPC, and
# serves /uploads from var/uploads. It uses a high port so no root is needed.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
PORT="${IMAGENOTE_NGINX_PORT:-8088}"
RUN_DIR="${ROOT}/var/run/imagenote"
LOG_DIR="${ROOT}/var/log/imagenote"
NGINX_DIR="${ROOT}/var/nginx"
NGINX_ROOT="${ROOT}/.deps/nginx-root"
NGINX_BIN=""
MIME_TYPES=""
CONFIG="${NGINX_DIR}/nginx.conf"
PID_FILE="${RUN_DIR}/nginx.pid"
FRONTEND_ROOT="${ROOT}/frontend/dist"
UPLOAD_ROOT="${ROOT}/var/uploads"
BACKEND_API="http://127.0.0.1:8080"

usage() {
  cat <<'EOF'
Usage: scripts/start_nginx.sh

Starts project-local Nginx on 0.0.0.0:8088 (override IMAGENOTE_NGINX_PORT):
  /        frontend/dist
  /api/    -> 127.0.0.1:8080 bRPC
  /healthz /readyz -> bRPC
  /uploads -> var/uploads
  /nginx_status -> loopback only

The bRPC backend must already be running (scripts/start_all.sh). If Nginx is
not installed, a user-local binary is extracted from Ubuntu packages into
.deps/nginx-root; no sudo is used.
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

provision_nginx() {
  if [[ -x "${NGINX_ROOT}/usr/sbin/nginx" ]]; then
    NGINX_BIN="${NGINX_ROOT}/usr/sbin/nginx"
    MIME_TYPES="${NGINX_ROOT}/etc/nginx/mime.types"
    return
  fi
  if command -v nginx >/dev/null 2>&1; then
    NGINX_BIN="$(command -v nginx)"
    MIME_TYPES="/etc/nginx/mime.types"
    return
  fi
  if ! command -v apt-get >/dev/null 2>&1 || ! command -v dpkg-deb >/dev/null 2>&1; then
    echo "error: nginx is not installed and apt-get/dpkg-deb are unavailable" >&2
    exit 1
  fi

  echo "provisioning user-local Nginx into .deps/nginx-root..."
  mkdir -p "${ROOT}/.deps/nginx-pkgs" "${NGINX_ROOT}"
  (
    cd "${ROOT}/.deps/nginx-pkgs"
    apt-get download nginx-core nginx-common >/dev/null
  )
  for deb in "${ROOT}"/.deps/nginx-pkgs/*.deb; do
    dpkg-deb -x "${deb}" "${NGINX_ROOT}"
  done
  NGINX_BIN="${NGINX_ROOT}/usr/sbin/nginx"
  MIME_TYPES="${NGINX_ROOT}/etc/nginx/mime.types"
}

provision_nginx
if [[ ! -x "${NGINX_BIN}" || ! -f "${MIME_TYPES}" ]]; then
  echo "error: Nginx binary or mime.types is missing" >&2
  exit 1
fi
if [[ ! -f "${FRONTEND_ROOT}/index.html" ]] ||
  [[ -n "$(find "${ROOT}/frontend/src" "${ROOT}/frontend/index.html" \
    "${ROOT}/frontend/package.json" -newer "${FRONTEND_ROOT}/index.html" \
    -print -quit 2>/dev/null)" ]]; then
  echo "building frontend for Nginx..."
  (cd "${ROOT}/frontend" && npm run build)
fi
backend_ready=0
for _ in $(seq 1 30); do
  if curl -fsS --max-time 2 "${BACKEND_API}/readyz" >/dev/null 2>&1; then
    backend_ready=1
    break
  fi
  sleep 0.5
done
if [[ "${backend_ready}" != "1" ]]; then
  echo "error: backend is not ready at ${BACKEND_API}" >&2
  echo "       start it first with ./scripts/start_all.sh" >&2
  exit 1
fi

mkdir -p "${RUN_DIR}" "${LOG_DIR}" "${NGINX_DIR}/tmp/client_body" \
  "${NGINX_DIR}/tmp/proxy" "${NGINX_DIR}/tmp/fastcgi" \
  "${NGINX_DIR}/tmp/uwsgi" "${NGINX_DIR}/tmp/scgi" "${UPLOAD_ROOT}"

if [[ -f "${PID_FILE}" ]]; then
  old_pid="$(cat "${PID_FILE}" 2>/dev/null || true)"
  if [[ "${old_pid}" =~ ^[0-9]+$ ]] && kill -0 "${old_pid}" 2>/dev/null; then
    echo "stopping previous Nginx (pid ${old_pid})..."
    "${ROOT}/scripts/stop_nginx.sh" >/dev/null || true
  else
    rm -f "${PID_FILE}"
  fi
fi

cat >"${CONFIG}" <<EOF
worker_processes 1;
pid ${PID_FILE};
lock_file ${NGINX_DIR}/nginx.lock;
error_log ${LOG_DIR}/nginx-error.log warn;

events {
    worker_connections 1024;
}

http {
    include ${MIME_TYPES};
    default_type application/octet-stream;
    access_log ${LOG_DIR}/nginx-access.log;
    sendfile on;
    tcp_nopush on;
    keepalive_timeout 65;
    client_max_body_size 12m;

    client_body_temp_path ${NGINX_DIR}/tmp/client_body;
    proxy_temp_path ${NGINX_DIR}/tmp/proxy;
    fastcgi_temp_path ${NGINX_DIR}/tmp/fastcgi;
    uwsgi_temp_path ${NGINX_DIR}/tmp/uwsgi;
    scgi_temp_path ${NGINX_DIR}/tmp/scgi;

    limit_req_zone \$binary_remote_addr zone=imagenote_api:10m rate=20r/s;
    limit_req_zone \$binary_remote_addr zone=imagenote_login:10m rate=5r/s;
    limit_req_status 429;

    upstream imagenote_backend {
        server 127.0.0.1:8080;
        keepalive 32;
    }

    server {
        listen 0.0.0.0:${PORT};
        server_name _;
        server_tokens off;
        root ${FRONTEND_ROOT};
        index index.html;

        add_header X-Content-Type-Options nosniff always;
        add_header X-Frame-Options DENY always;
        add_header Referrer-Policy strict-origin-when-cross-origin always;
        add_header Permissions-Policy "camera=(), microphone=(), geolocation=()" always;
        add_header Content-Security-Policy "default-src 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'; script-src 'self'; connect-src 'self'; frame-ancestors 'none'" always;

        location / {
            try_files \$uri \$uri/ /index.html;
        }

        location = /healthz {
            proxy_http_version 1.1;
            proxy_set_header Host \$host;
            proxy_set_header X-Real-IP \$remote_addr;
            proxy_set_header X-Forwarded-For \$proxy_add_x_forwarded_for;
            proxy_set_header X-Forwarded-Proto \$scheme;
            proxy_pass http://imagenote_backend;
        }

        location = /readyz {
            proxy_http_version 1.1;
            proxy_set_header Host \$host;
            proxy_set_header X-Real-IP \$remote_addr;
            proxy_set_header X-Forwarded-For \$proxy_add_x_forwarded_for;
            proxy_set_header X-Forwarded-Proto \$scheme;
            proxy_pass http://imagenote_backend;
        }

        location = /api/v1/user/login {
            limit_req zone=imagenote_login burst=5 nodelay;
            proxy_http_version 1.1;
            proxy_set_header Host \$host;
            proxy_set_header X-Real-IP \$remote_addr;
            proxy_set_header X-Forwarded-For \$proxy_add_x_forwarded_for;
            proxy_set_header X-Forwarded-Proto \$scheme;
            proxy_set_header Connection "";
            proxy_pass http://imagenote_backend;
        }

        location /api/ {
            limit_req zone=imagenote_api burst=40 nodelay;
            proxy_http_version 1.1;
            proxy_set_header Host \$host;
            proxy_set_header X-Real-IP \$remote_addr;
            proxy_set_header X-Forwarded-For \$proxy_add_x_forwarded_for;
            proxy_set_header X-Forwarded-Proto \$scheme;
            proxy_set_header Connection "";
            proxy_pass http://imagenote_backend;
        }

        location /uploads/ {
            alias ${UPLOAD_ROOT}/;
            autoindex off;
            add_header X-Content-Type-Options nosniff always;
            add_header Cache-Control "public, max-age=31536000, immutable" always;
        }

        location = /nginx_status {
            stub_status;
            allow 127.0.0.1;
            deny all;
        }
    }
}
EOF

# The distro binary opens its compile-time /var/log/nginx/error.log before
# reading our config; filter that harmless permission alert for non-root use.
run_nginx() {
  local output status
  if output="$("$@" 2>&1)"; then
    status=0
  else
    status=$?
  fi
  printf '%s\n' "${output}" | grep -v 'could not open error log file' || true
  return "${status}"
}

run_nginx "${NGINX_BIN}" -g "error_log ${LOG_DIR}/nginx-error.log;" -p "${NGINX_DIR}/" -c "${CONFIG}" -t
run_nginx "${NGINX_BIN}" -g "error_log ${LOG_DIR}/nginx-error.log;" -p "${NGINX_DIR}/" -c "${CONFIG}"

ready=0
for _ in $(seq 1 50); do
  if curl -fsS --max-time 1 "http://127.0.0.1:${PORT}/healthz" >/dev/null 2>&1; then
    ready=1
    break
  fi
  sleep 0.1
done
if [[ "${ready}" != "1" ]]; then
  echo "error: Nginx did not become ready; see ${LOG_DIR}/nginx-error.log" >&2
  tail -n 30 "${LOG_DIR}/nginx-error.log" >&2 || true
  exit 1
fi

LAN_IP="$(hostname -I 2>/dev/null | awk '{print $1}')"
echo "Nginx is running on 0.0.0.0:${PORT}"
echo "  Local: http://127.0.0.1:${PORT}"
if [[ -n "${LAN_IP}" ]]; then
  echo "  LAN:   http://${LAN_IP}:${PORT}"
fi
echo "  Status: http://127.0.0.1:${PORT}/nginx_status"
echo "  Logs:   ${LOG_DIR}/nginx-{access,error}.log"

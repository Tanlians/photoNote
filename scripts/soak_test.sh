#!/usr/bin/env bash
# Soak wrapper around scripts/load_test.py. Samples backend RSS, memory and
# socket counts while the load runs so slow leaks are visible afterwards.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
DURATION=14400
RATE=100
CONCURRENCY=16
SAMPLE_INTERVAL=60
BASE_URL="${IMAGENOTE_API_BASE:-http://127.0.0.1:8080}"
STATE_DIR="${ROOT}/var/run/imagenote"
OUT_DIR="${ROOT}/var/load"

usage() {
  cat <<'EOF'
Usage: scripts/soak_test.sh [--duration SECONDS] [--rate RPS] [--concurrency N]
                            [--sample-interval SECONDS] [--base-url URL]

Runs the public notes-list scenario and samples the backend process RSS,
system memory and socket counts. Defaults to the 4-hour soak profile:
duration=14400 seconds, rate=100 QPS, concurrency=16.

The backend must already be running via scripts/start_all.sh.
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --duration)
      [[ $# -ge 2 ]] || { echo "error: --duration requires a value" >&2; exit 2; }
      DURATION="$2"
      shift 2
      ;;
    --rate)
      [[ $# -ge 2 ]] || { echo "error: --rate requires a value" >&2; exit 2; }
      RATE="$2"
      shift 2
      ;;
    --concurrency)
      [[ $# -ge 2 ]] || { echo "error: --concurrency requires a value" >&2; exit 2; }
      CONCURRENCY="$2"
      shift 2
      ;;
    --sample-interval)
      [[ $# -ge 2 ]] || { echo "error: --sample-interval requires a value" >&2; exit 2; }
      SAMPLE_INTERVAL="$2"
      shift 2
      ;;
    --base-url)
      [[ $# -ge 2 ]] || { echo "error: --base-url requires a value" >&2; exit 2; }
      BASE_URL="$2"
      shift 2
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

BACKEND_PID=""
if [[ -f "${STATE_DIR}/backend.pid" ]]; then
  BACKEND_PID="$(cat "${STATE_DIR}/backend.pid" 2>/dev/null || true)"
fi
if [[ -z "${BACKEND_PID}" ]] || ! kill -0 "${BACKEND_PID}" 2>/dev/null; then
  echo "error: backend is not running (start it with scripts/start_all.sh)" >&2
  exit 1
fi

mkdir -p "${OUT_DIR}"
STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
SAMPLE_LOG="${OUT_DIR}/soak-${STAMP}.samples.log"
RESULT_JSON="${OUT_DIR}/soak-${STAMP}.json"

sample() {
  {
    echo "timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    if kill -0 "${BACKEND_PID}" 2>/dev/null; then
      echo "backend_rss_kb=$(ps -o rss= -p "${BACKEND_PID}" | tr -d ' ')"
      echo "backend_threads=$(ps -o nlwp= -p "${BACKEND_PID}" | tr -d ' ')"
    else
      echo "backend_process=missing"
    fi
    free -m | awk '/^Mem:/ {print "mem_used_mb=" $3 " mem_available_mb=" $7}'
    ss -s 2>/dev/null | awk '/^TCP:/ {gsub(/,/, "", $4); gsub(/[),]/, "", $10); print "tcp_sockets=" $2 " established=" $4 " timewait=" $10}' || true
  } >>"${SAMPLE_LOG}"
}

sample
sampler() {
  while kill -0 "${BACKEND_PID}" 2>/dev/null; do
    sleep "${SAMPLE_INTERVAL}"
    sample
  done
}
sampler &
SAMPLER_PID=$!
cleanup() {
  kill "${SAMPLER_PID}" 2>/dev/null || true
  wait "${SAMPLER_PID}" 2>/dev/null || true
}
trap cleanup EXIT

echo "soak: duration=${DURATION}s rate=${RATE} concurrency=${CONCURRENCY}"
echo "samples: ${SAMPLE_LOG}"
echo "result:  ${RESULT_JSON}"
set +e
python3 "${ROOT}/scripts/load_test.py" \
  --base-url "${BASE_URL}" --scenario read \
  --rate "${RATE}" --duration "${DURATION}" --concurrency "${CONCURRENCY}" \
  --json-out "${RESULT_JSON}"
STATUS=$?
set -e

cleanup
trap - EXIT
echo "soak complete; first/last samples:"
head -n 5 "${SAMPLE_LOG}"
echo "..."
tail -n 5 "${SAMPLE_LOG}"
exit "${STATUS}"

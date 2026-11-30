#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/../env.sh"

BIN="$SCRIPT_DIR/build/http_demo"
PORT="${TEST_PORT:-18080}"
ROOT="$SCRIPT_DIR/public"
TMP_DIR="$(mktemp -d)"
SERVER_LOG="$TMP_DIR/server.log"

if [[ ! -x "$BIN" ]]; then
    echo "FAIL: $BIN has not been built"
    exit 1
fi

"$BIN" --root="$ROOT" --port="$PORT" >"$SERVER_LOG" 2>&1 &
SERVER_PID=$!
cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
    rm -f "$ROOT/__smoke_test.txt"
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

ready=0
for _ in $(seq 1 50); do
    if curl -fsS -o /dev/null "http://127.0.0.1:$PORT/" 2>/dev/null; then
        ready=1
        break
    fi
    sleep 0.2
done
if [[ "$ready" != "1" ]]; then
    echo "FAIL: server did not become ready"
    cat "$SERVER_LOG"
    exit 1
fi

HOME_BODY="$(curl -fsS "http://127.0.0.1:$PORT/")"
grep -q 'bRPC HTTP Demo' <<<"$HOME_BODY" || {
    echo "FAIL: index page content missing"
    exit 1
}

API_BODY="$(curl -fsS "http://127.0.0.1:$PORT/api/hello?name=Alice")"
grep -q '"message":"Hello, Alice!"' <<<"$API_BODY" || {
    echo "FAIL: API response unexpected: $API_BODY"
    exit 1
}

printf 'static file smoke test\n' >"$ROOT/__smoke_test.txt"
STATIC_BODY="$(curl -fsS "http://127.0.0.1:$PORT/__smoke_test.txt")"
grep -q 'static file smoke test' <<<"$STATIC_BODY" || {
    echo "FAIL: static file content missing"
    exit 1
}

MISSING_CODE="$(curl -s -o /dev/null -w '%{http_code}' "http://127.0.0.1:$PORT/does-not-exist")"
[[ "$MISSING_CODE" == "404" ]] || {
    echo "FAIL: expected 404, got $MISSING_CODE"
    exit 1
}

TRAVERSAL_CODE="$(curl -s --path-as-is -o "$TMP_DIR/traversal.out" -w '%{http_code}' \
    "http://127.0.0.1:$PORT/../etc/passwd")"
[[ "$TRAVERSAL_CODE" != "200" ]] || {
    echo "FAIL: path traversal was served"
    exit 1
}
if grep -q 'root:' "$TMP_DIR/traversal.out"; then
    echo "FAIL: system file content leaked"
    exit 1
fi

echo "PASS: static page, API, 404 and traversal checks"

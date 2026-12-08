#!/usr/bin/env python3
"""Small dependency-free HTTP load tester for the ImageNote API.

Examples:
  ./scripts/load_test.py --scenario read --rate 100 --duration 30
  ./scripts/load_test.py --scenario me --rate 100 --username load --password ...
  ./scripts/load_test.py --scenario upload --rate 20 --duration 15 --token ...

This is intentionally simple (stdlib only). It measures the bRPC gateway and
MySQL/Redis path; image downloads must be measured against Nginx separately.
"""
from __future__ import annotations

import argparse
import base64
import http.client
import json
import math
import os
import ssl
import sys
import threading
import time
import urllib.parse
import uuid
from dataclasses import dataclass, field

PNG_BYTES = base64.b64decode(
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAFgwJ/"
    "lK3uVQAAAABJRU5ErkJggg=="
)
MAX_LATENCY_MS = 60_000


@dataclass
class Stats:
    lock: threading.Lock = field(default_factory=threading.Lock)
    buckets: list[int] = field(default_factory=lambda: [0] * (MAX_LATENCY_MS + 1))
    success: int = 0
    errors: int = 0
    statuses: dict[int, int] = field(default_factory=dict)
    error_samples: list[str] = field(default_factory=list)

    def record(self, latency_ms: float, status: int, ok: bool, error: str = "") -> None:
        bucket = min(max(int(latency_ms), 0), MAX_LATENCY_MS)
        with self.lock:
            self.buckets[bucket] += 1
            if ok:
                self.success += 1
            else:
                self.errors += 1
                if error and len(self.error_samples) < 5:
                    self.error_samples.append(error[:200])
            if status > 0:
                self.statuses[status] = self.statuses.get(status, 0) + 1

    def snapshot(self) -> dict:
        with self.lock:
            total = self.success + self.errors
            percentiles = {}
            for name, fraction in (("p50", 0.50), ("p95", 0.95), ("p99", 0.99)):
                target = math.ceil(total * fraction)
                running = 0
                value = 0
                for index, count in enumerate(self.buckets):
                    running += count
                    if running >= target:
                        value = index
                        break
                percentiles[name] = value
            return {
                "requests": total,
                "success": self.success,
                "errors": self.errors,
                "success_rate": round(self.success / total, 6) if total else 0.0,
                "latency_ms": percentiles,
                "statuses": {str(k): v for k, v in sorted(self.statuses.items())},
                "error_samples": list(self.error_samples),
            }


class Scheduler:
    def __init__(self, start: float, rate: float) -> None:
        self._next = start
        self._interval = 1.0 / rate
        self._lock = threading.Lock()

    def next_slot(self) -> float:
        with self._lock:
            now = time.monotonic()
            slot = max(now, self._next)
            self._next = slot + self._interval
            return slot


class ClientPool:
    def __init__(self, scheme: str, host: str, port: int, timeout: float) -> None:
        self._scheme = scheme
        self._host = host
        self._port = port
        self._timeout = timeout

    def connect(self) -> http.client.HTTPConnection:
        if self._scheme == "https":
            return http.client.HTTPSConnection(
                self._host, self._port, timeout=self._timeout,
                context=ssl.create_default_context(),
            )
        return http.client.HTTPConnection(self._host, self._port, timeout=self._timeout)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="ImageNote HTTP load test")
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    parser.add_argument(
        "--scenario",
        choices=("read", "me", "detail", "interactions", "upload"),
        default="read",
    )
    parser.add_argument("--rate", type=float, default=100.0, help="target requests/sec; 0 = closed loop")
    parser.add_argument("--concurrency", type=int, default=16)
    parser.add_argument("--duration", type=float, default=30.0, help="measured seconds")
    parser.add_argument("--warmup", type=float, default=0.0, help="discarded warmup seconds")
    parser.add_argument("--note-id", type=int, default=0)
    parser.add_argument("--token", default="")
    parser.add_argument("--username", default="")
    parser.add_argument("--password", default="")
    parser.add_argument("--timeout", type=float, default=5.0)
    parser.add_argument("--json-out", default="")
    parser.add_argument("--min-success-rate", type=float, default=0.99)
    parser.add_argument("--keep-uploads", action="store_true")
    return parser.parse_args()


def api_root(base_url: str) -> str:
    root = base_url.rstrip("/")
    return root if root.endswith("/api/v1") else root + "/api/v1"


def split_base(base_url: str) -> tuple[str, str, int]:
    parsed = urllib.parse.urlsplit(base_url)
    if parsed.scheme not in ("http", "https") or not parsed.hostname:
        raise SystemExit(f"invalid base URL: {base_url}")
    port = parsed.port or (443 if parsed.scheme == "https" else 80)
    return parsed.scheme, parsed.hostname, port


def login(root: str, pooled: ClientPool, username: str, password: str) -> str:
    conn = pooled.connect()
    payload = json.dumps({"username": username, "password": password}).encode()
    try:
        conn.request(
            "POST",
            root + "/user/login",
            body=payload,
            headers={"Content-Type": "application/json", "Accept": "application/json"},
        )
        response = conn.getresponse()
        body = response.read()
    finally:
        conn.close()
    if response.status != 200:
        raise SystemExit(f"login failed: HTTP {response.status}: {body[:200]!r}")
    envelope = json.loads(body)
    token = envelope.get("data", {}).get("token", "")
    if not token:
        raise SystemExit("login response has no token")
    return token


def upload_request(root: str, token: str) -> tuple[str, dict[str, str], bytes]:
    boundary = "----imagenote-" + uuid.uuid4().hex
    body = (
        f"--{boundary}\r\n"
        'Content-Disposition: form-data; name="file"; filename="load.png"\r\n'
        "Content-Type: image/png\r\n\r\n"
    ).encode() + PNG_BYTES + f"\r\n--{boundary}--\r\n".encode()
    headers = {
        "Content-Type": f"multipart/form-data; boundary={boundary}",
        "Accept": "application/json",
    }
    if token:
        headers["Authorization"] = f"Bearer {token}"
    return root + "/images/upload", headers, body


def scenario_request(
    args: argparse.Namespace, root: str, token: str
) -> tuple[str, str, dict[str, str], bytes | None]:
    headers = {"Accept": "application/json"}
    if token:
        headers["Authorization"] = f"Bearer {token}"
    if args.scenario == "read":
        return "GET", root + "/notes?limit=20", headers, None
    if args.scenario == "me":
        return "GET", root + "/user/me", headers, None
    if args.scenario == "detail":
        if args.note_id <= 0:
            raise SystemExit("--note-id is required for detail")
        return "GET", root + f"/notes/{args.note_id}", headers, None
    if args.scenario == "interactions":
        if args.note_id <= 0:
            raise SystemExit("--note-id is required for interactions")
        return "GET", root + f"/notes/{args.note_id}/interactions", headers, None
    path, upload_headers, body = upload_request(root, token)
    upload_headers["Accept"] = "application/json"
    return "POST", path, upload_headers, body


def validate_response(status: int, body: bytes) -> tuple[bool, str]:
    if status not in (200, 201):
        return False, f"HTTP {status}: {body[:160]!r}"
    try:
        envelope = json.loads(body)
    except json.JSONDecodeError:
        return False, "response is not JSON"
    if envelope.get("code") != 0:
        return False, f"envelope code={envelope.get('code')}: {envelope.get('message')}"
    return True, ""


def run_phase(
    args: argparse.Namespace,
    root: str,
    pooled: ClientPool,
    token: str,
    seconds: float,
    stats: Stats,
    upload_ids: list[int],
    ids_lock: threading.Lock,
) -> None:
    if seconds <= 0:
        return
    start = time.monotonic()
    deadline = start + seconds
    scheduler = Scheduler(start, args.rate) if args.rate > 0 else None
    stop = threading.Event()
    method, path, base_headers, body = scenario_request(args, root, token)

    def worker() -> None:
        conn = pooled.connect()
        while not stop.is_set():
            if scheduler is not None:
                slot = scheduler.next_slot()
                now = time.monotonic()
                if slot > deadline:
                    break
                if slot > now:
                    stop.wait(slot - now)
                    if stop.is_set():
                        break
            if time.monotonic() >= deadline:
                break

            started = time.perf_counter()
            status = 0
            ok = False
            error = ""
            try:
                conn.request(method, path, body=body, headers=base_headers)
                response = conn.getresponse()
                response_body = response.read()
                status = response.status
                ok, error = validate_response(status, response_body)
                if ok and args.scenario == "upload":
                    try:
                        envelope = json.loads(response_body)
                        media_id = int(envelope["data"]["image"]["id"])
                        with ids_lock:
                            upload_ids.append(media_id)
                    except (KeyError, TypeError, ValueError, json.JSONDecodeError):
                        ok, error = False, "upload response has no image id"
            except (OSError, http.client.HTTPException) as exc:
                error = f"{type(exc).__name__}: {exc}"
                try:
                    conn.close()
                except OSError:
                    pass
                conn = pooled.connect()
            finally:
                latency_ms = (time.perf_counter() - started) * 1000.0
                stats.record(latency_ms, status, ok, error)
        conn.close()

    threads = [threading.Thread(target=worker, daemon=True) for _ in range(args.concurrency)]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    stop.set()


def cleanup_uploads(root: str, pooled: ClientPool, token: str, ids: list[int]) -> tuple[int, int]:
    conn = pooled.connect()
    removed = 0
    failed = 0
    try:
        for media_id in ids:
            try:
                conn.request(
                    "DELETE",
                    root + f"/images/{media_id}",
                    headers={"Authorization": f"Bearer {token}", "Accept": "application/json"},
                )
                response = conn.getresponse()
                response.read()
                if response.status == 200:
                    removed += 1
                else:
                    failed += 1
            except (OSError, http.client.HTTPException):
                failed += 1
                try:
                    conn.close()
                except OSError:
                    pass
                conn = pooled.connect()
    finally:
        conn.close()
    return removed, failed


def main() -> int:
    args = parse_args()
    if args.concurrency < 1 or args.concurrency > 512:
        raise SystemExit("--concurrency must be between 1 and 512")
    if args.duration <= 0:
        raise SystemExit("--duration must be positive")
    if args.scenario == "upload" and not (args.token or args.username):
        raise SystemExit("upload requires --token or --username/--password")

    root = api_root(args.base_url)
    scheme, host, port = split_base(args.base_url)
    pooled = ClientPool(scheme, host, port, args.timeout)
    token = args.token
    if not token and args.username:
        token = login(root, pooled, args.username, args.password)
    if args.scenario == "me" and not token:
        raise SystemExit("me requires --token or --username/--password")

    stats = Stats()
    upload_ids: list[int] = []
    ids_lock = threading.Lock()
    started_at = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())

    if args.warmup > 0:
        run_phase(args, root, pooled, token, args.warmup, Stats(), upload_ids, ids_lock)
    phase_start = time.monotonic()
    run_phase(args, root, pooled, token, args.duration, stats, upload_ids, ids_lock)
    elapsed = time.monotonic() - phase_start

    result = stats.snapshot()
    result.update(
        {
            "started_at": started_at,
            "scenario": args.scenario,
            "base_url": args.base_url,
            "rate": args.rate,
            "concurrency": args.concurrency,
            "duration_seconds": round(elapsed, 3),
            "throughput_rps": round(result["requests"] / elapsed, 2) if elapsed else 0.0,
        }
    )

    if args.scenario == "upload" and token and not args.keep_uploads and upload_ids:
        removed, failed = cleanup_uploads(root, pooled, token, upload_ids)
        result["upload_cleanup"] = {"removed": removed, "failed": failed}

    print(json.dumps(result, indent=2, ensure_ascii=False))
    if args.json_out:
        with open(args.json_out, "w", encoding="utf-8") as handle:
            json.dump(result, handle, indent=2, ensure_ascii=False)
            handle.write("\n")
    return 0 if result["success_rate"] >= args.min_success_rate else 1


if __name__ == "__main__":
    sys.exit(main())

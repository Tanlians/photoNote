# Operations runbook (Phase 7)

This runbook covers load testing, health snapshots, backup/restore and the
soak profile. Local results on a 4-core/8 GB VM are baselines, not production
guarantees.

## Ports and processes

| Component | Address | Notes |
|---|---|---|
| Vue frontend | `127.0.0.1:5173` (Vite) / Nginx in production | dev only |
| bRPC HTTP gateway | `127.0.0.1:8080` | application API |
| bRPC internal status | `127.0.0.1:8081/status` | built-in counters |
| MySQL | `127.0.0.1:3307` local, 3306 default | source of truth |
| Redis | `127.0.0.1:6379` | cache/limiter/maintenance |

## Health snapshot

```bash
./scripts/health_snapshot.sh
```

Prints `/healthz`, `/readyz`, bRPC `/status`, MySQL connection/query counters,
Redis memory/clients, memory, disk, sockets and the last backend log lines.
Exits non-zero when healthz or readyz is not 200.

Recommended production additions:

- `node_exporter` for host CPU/memory/disk/network.
- `mysqld_exporter` for InnoDB buffer pool, locks, connections and slow queries.
- `redis_exporter` for memory, evictions and rejected connections.
- Nginx `stub_status` or the Prometheus Nginx exporter.
- Alert on `readyz != 200`, sustained p99 latency, DB threads running, Redis
  rejected connections, disk > 80%, and process RSS slope over hours.

Example scrape/alert files live in `deploy/monitoring/`:

```text
prometheus.yml.example   scrape bRPC /brpc_metrics, node/mysql/redis/blackbox
blackbox.yml.example     health/readiness probe module
alerts.yml.example       readyz, latency, bRPC workers, MySQL, Redis, disk
```

bRPC exposes Prometheus text metrics directly at:

```text
http://127.0.0.1:8081/brpc_metrics?format=prometheus
```

Useful series include `rpc_server_8080_concurrency`,
`rpc_server_8080_eps`, `bthread_worker_usage`, `rpc_socket_count` and
`bthread_worker_usage_0`.

They are templates only: install the exporters, adjust hosts/mountpoints, and
run `promtool check config` / `promtool check rules` before deployment. The
`backend_rss_kb` series in soak logs is the short-term check for RSS growth.

## API load test

The dependency-free tester lives in `scripts/load_test.py`:

```bash
# public notes list
./scripts/load_test.py --scenario read --rate 100 --duration 30

# authenticated session lookup
./scripts/load_test.py --scenario me --rate 100 --duration 30 \
  --username load_user --password '...'

# note detail and interaction summary
./scripts/load_test.py --scenario detail --note-id 28 --rate 300 --duration 15
./scripts/load_test.py --scenario interactions --note-id 28 --rate 300 --duration 15

# image upload; created media is deleted afterwards unless --keep-uploads
./scripts/load_test.py --scenario upload --rate 20 --duration 10 \
  --username load_user --password '...'
```

Options: `--warmup`, `--concurrency`, `--timeout`, `--json-out`,
`--min-success-rate`. The script exits non-zero below the success threshold.
Image download/GET is intentionally not tested here; it must be measured
against Nginx, not bRPC.

### Measured baseline (2026-12-08, local VM)

Before the notes-list N+1 fix, 300 QPS produced `503 database unavailable` and
p99 ≈ 1.5 s. `MySqlNoteRepository` now loads all `note_media` rows for a page in
one `IN (...)` query instead of one query per note.

After the fix:

| Scenario | Rate | Duration | Requests | Success | p95 | p99 | RPS |
|---|---:|---:|---:|---:|---:|---:|---:|
| read | 100 | 15s | 1500 | 100% | 3 ms | 5 ms | 100.0 |
| read | 300 | 15s | 4500 | 100% | 3 ms | 5 ms | 300.0 |
| read | 500 | 15s | 7498 | 100% | 3 ms | 5 ms | 499.6 |
| read | 800 | 10s | 7998 | 100% | 4 ms | 5 ms | 799.7 |
| read | 1000 | 10s | 9994 | 100% | 4 ms | 8 ms | 999.1 |
| me | 300 | 15s | 4500 | 100% | 3 ms | 5 ms | 300.0 |
| detail | 300 | 10s | 2998 | 100% | 3 ms | 4 ms | 299.8 |
| interactions | 300 | 10s | 2996 | 100% | 3 ms | 17 ms | 299.6 |
| upload | 20 | 10s | 200 | 100% | 113 ms | 166 ms | 20.0 |

Dataset was small (8 notes, 131 users). The 500–1000 QPS numbers are read-only
after the connection pool is warm and the load generator shares the same 4-core
host. A cold-start 500 QPS burst once reached MySQL
`Max_used_connections=152 > max_connections=151` and produced 503s; after warmup
the same load was clean. Raise MySQL `max_connections` (for example 300–500),
review the bRPC pool, and ramp traffic gradually before production use. Re-run
with production-sized data and Nginx TLS before making capacity claims.

## MySQL query benchmark

`sysbench` is not bundled. `scripts/mysql_bench.sh` uses the MySQL-provided
`mysqlslap` to measure the notes-list query:

```bash
./scripts/mysql_bench.sh --concurrency 8 --iterations 3 --queries 2000
```

Local baseline: 2000 queries, 8 clients, average 0.228 s (≈ 8.8k queries/s).
This is query-level only and does not include JSON, auth or filesystem work.

## Media integrity and key migration

```bash
# Read-only comparison of media_objects and storage.root
./scripts/media_storage_tool.py check
./scripts/media_storage_tool.py check --json --skip-checksum

# Legacy extensionless keys: dry-run first, then apply after a backup
./scripts/media_storage_tool.py migrate-keys
./scripts/media_storage_tool.py migrate-keys --apply

# Backfill SHA-256 for rows created before the integrity migration
./scripts/media_storage_tool.py backfill-checksums
./scripts/media_storage_tool.py backfill-checksums --apply
```

The check reports missing files, untracked files, size/SHA-256 mismatches,
missing checksums and legacy keys. It never deletes data. Run a backup before
`--apply` operations.

New objects are `0644` in `0755` directories so Nginx can read them. After
changing the storage location or Nginx worker user, existing objects may need:

```bash
find /srv/photoNote/uploads -type d -exec chmod 0755 {} +
find /srv/photoNote/uploads -type f -exec chmod 0644 {} +
```

## Soak profile

```bash
# backend must be running via scripts/start_all.sh
./scripts/soak_test.sh --duration 14400 --rate 100 --concurrency 16
```

The wrapper samples backend RSS/threads, free memory and TCP sockets every
60 seconds into `var/load/soak-<timestamp>.samples.log`; the load result is
written next to it as JSON. A short smoke run is:

```bash
./scripts/soak_test.sh --duration 8 --rate 100 --sample-interval 2
```

A 60-second local run at 100 QPS completed 6000/6000 requests with p95 3 ms,
p99 4 ms; backend RSS moved from 38,992 KB to 39,072 KB and threads stayed at
17. Acceptance still requires a 2–4 hour run with no sustained RSS slope,
connection leak, queue growth, or error-rate increase.

## Backup

```bash
./scripts/backup.sh
# optional off-machine copy of the snapshot
IMAGENOTE_BACKUP_REMOTE=backup-host:/srv/photoNote ./scripts/backup.sh
```

The snapshot contains `db.sql.gz`, `uploads.tar.gz`, `manifest.txt` and
`SHA256SUMS` under `var/backups/<UTC timestamp>/`. `mysqldump` uses
`--single-transaction`; uploads are archived separately because MySQL and the
filesystem do not share a transaction.

Production requirements:

- Copy snapshots to a different machine/object store; local backup alone is not
  disaster recovery.
- Retain multiple generations and monitor backup age/size.
- Protect the archive directory permissions (`umask 077` is set by the script).

## Restore drill

```bash
# verify checksums, restore DB and uploads (destructive, requires --yes)
./scripts/restore.sh --from var/backups/<timestamp> --yes
```

For a non-destructive drill into another existing database:

```bash
./scripts/restore.sh --from var/backups/<timestamp> \
  --database imagenote_restore --uploads-root /tmp/restore-uploads --yes
```

The script verifies `SHA256SUMS` when present, moves existing uploads aside as
`<root>.pre-restore-<timestamp>`, then extracts the archive. The restore was
exercised locally against the `imagenote` database and a temporary uploads
directory; an off-machine restore still needs to be performed in the target
environment.

## Remaining Phase 7 work

- 2–4 hour soak execution on the target host.
- Nginx image GET benchmark with TLS and production static files.
- Off-machine backup copy and restore drill.
- Prometheus/Grafana exporters and alert rules.

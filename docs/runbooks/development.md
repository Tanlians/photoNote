# Development runbook

## Build and unit tests

```bash
cd /home/land/lllttt/bbrpc
source ./env.sh
./scripts/build.sh
./scripts/test_unit.sh
```

## One-command development stack

Start all local services:

```bash
cd /home/land/lllttt/bbrpc
./scripts/start_all.sh
```

This starts, in order, local MySQL (3307), Redis (6379), the bRPC backend and
the Vite dev server. Services already listening are skipped. The frontend binds
`0.0.0.0:5173` by default so it is reachable from other machines; use
`--host 127.0.0.1` to keep it local. The script prints local/LAN URLs, image
base URL, PID file and log locations.

Required behavior:

- Backend sources newer than `build/backend/app/imagenote_server` trigger
  `scripts/build.sh` automatically.
- Missing `config/imagenote.conf` is copied from the example; missing frontend
  dependencies trigger `npm install`.
- PID files: `var/run/imagenote/{backend,frontend,redis,nginx}.pid`.
- Logs: `var/log/imagenote/{backend,frontend,redis}.log`,
  `var/log/imagenote/nginx-{access,error}.log` and
  `var/log/imagenote/mysql-start.log`.
- MySQL/Redis are reused when already running; the script does not start a
  second process on the same port.

Stop everything:

```bash
./scripts/stop_all.sh
```

`stop_all.sh` stops the Vite frontend and backend first, then user-local MySQL
and Redis. A Redis instance managed by `redis-server.service` is restarted by
systemd after `SHUTDOWN`; the script detects this and prints:

```text
sudo systemctl stop redis-server
```

If you want `stop_all.sh` to manage Redis without sudo, stop the system unit
once and let `start_all.sh` launch a project-local Redis with its own PID file:

```bash
sudo systemctl stop redis-server
./scripts/start_all.sh
```

After that, `stop_all.sh` can stop Redis through its PID file until the system
unit is started again.

Use `--keep-deps` when MySQL/Redis are shared with other local projects:

```bash
./scripts/stop_all.sh --keep-deps
```

The script only kills processes recorded in its PID files; it never kills an
unknown process that happens to occupy port 5173 or 8080.

## Local Nginx (no sudo)

Start Vite and local Nginx together:

```bash
./scripts/start_all.sh --with-nginx
```

`--with-nginx` is additive: Vite remains on `5173` and is still reachable from
the LAN. To make Nginx the only public web entry, stop the stack first and use:

```bash
./scripts/stop_all.sh --keep-deps
./scripts/start_all.sh --nginx-only
```

`--nginx-only` builds `frontend/dist`, starts MySQL/Redis/backend/Nginx, and does
not start Vite. If an old Vite process is still listening on 5173, the script
prints a warning; stop it before relying on Nginx-only exposure.

Nginx serves on `0.0.0.0:8088`:

```text
/        -> frontend/dist
/api/    -> 127.0.0.1:8080 bRPC
/healthz -> 127.0.0.1:8080
/readyz  -> 127.0.0.1:8080
/uploads -> var/uploads
/nginx_status -> loopback only
```

Start/stop Nginx independently (the backend must already be ready):

```bash
./scripts/start_nginx.sh
./scripts/stop_nginx.sh
```

If no system `nginx` exists, `start_nginx.sh` downloads `nginx-core` and
`nginx-common` packages with `apt-get download` and extracts them into
`.deps/nginx-root`; it does not use sudo. The generated config is
`var/nginx/nginx.conf`, and `stop_all.sh` stops it through its PID file.

Local Nginx is HTTP on port 8088; the self-signed/TLS production example is
`deploy/nginx/imagenote-tls.conf.example`. `server.trusted_proxy_ip=127.0.0.1`
makes the backend trust Nginx's `X-Real-IP`, so login rate limiting and access
logs retain the real client IP.

## Manual server startup

```bash
source ./env.sh
cp config/imagenote.conf.example /tmp/imagenote.conf   # adjust ports/root
export IMAGENOTE_MYSQL_PASSWORD='...'                 # if needed
./build/backend/app/imagenote_server --config=/tmp/imagenote.conf
```

Default routes:

- `GET /healthz` (liveness, no dependencies)
- `GET /readyz` (MySQL/Redis probes; 503 when unavailable)
- `POST /api/v1/user/register`
- `POST /api/v1/user/login`
- `POST /api/v1/user/logout` (Bearer)
- `GET /api/v1/user/me` (Bearer)
- `GET /api/v1/users/{user_id}`
- `PATCH /api/v1/user/profile` (Bearer)
- `POST /api/v1/images/upload` (Bearer, multipart file field `file`)
- `GET /api/v1/images/{media_id}` (public metadata)
- `DELETE /api/v1/images/{media_id}` (Bearer, owner)
- `POST /api/v1/notes` (Bearer; note + ordered media IDs)
- `GET /api/v1/notes?limit=&cursor=` (public latest list)
- `GET /api/v1/notes/{note_id}` (public)
- `PATCH /api/v1/notes/{note_id}` (Bearer, owner)
- `DELETE /api/v1/notes/{note_id}` (Bearer, owner)
- `GET /api/v1/users/{user_id}/notes?limit=&cursor=` (public)
- `GET /api/v1/notes/{note_id}/comments?limit=` (public)
- `POST /api/v1/notes/{note_id}/comments` (Bearer)
- `DELETE /api/v1/comments/{comment_id}` (Bearer, author)
- `GET /api/v1/notes/{note_id}/interactions` (public; like/comment counts)
- `GET /api/v1/notes/{note_id}/like` (Bearer; caller like state + count)
- `PUT /api/v1/notes/{note_id}/like` (Bearer, idempotent)
- `DELETE /api/v1/notes/{note_id}/like` (Bearer, idempotent)
- main-port `/status` is a normal 404; brpc built-ins live on `internal_port`.
- `--show_version` prints the version.

Identity settings are loaded from `config/identity.conf` (or
`--identity_config=...`); if the file is absent the built-in defaults are used.
`login.max_attempts` (default 5) and `login.window_seconds` (default 900)
control username+IP login throttling; Redis is required and the limiter fails
closed if Redis is unavailable. See `docs/api/identity.md`,
`docs/database/identity-schema.md` and `docs/adr/0007-login-rate-limiting.md`.

Media image limit is 10 MiB. The example `server.max_body_size` must be raised
to cover multipart overhead (currently 12 MiB). In local development, the Vite
dev server serves `/uploads/*` through its dev middleware; production uses
Nginx directly from `storage.root` (see
`deploy/nginx/imagenote.conf.example`). Image binaries are not streamed by
bRPC. See `docs/api/media.md` and
`docs/database/media-schema.md`.

`Application` owns MySQL/Redis/LocalFileStorage and shuts the storage executor
down after the brpc server stops. SIGINT/SIGTERM are handled by brpc's
`RunUntilAskedToQuit`.

## Configuration and secrets

- File format: `key=value`; full-line `#` comments; unknown/duplicate keys fail.
- Passwords are **never** in the file:
  - `IMAGENOTE_MYSQL_PASSWORD`
  - `IMAGENOTE_REDIS_PASSWORD` (must be empty in Phase 1; Redis AUTH is not
    implemented).
- `mysql.connection_type` must be `pooled`.
- `storage.root` is created if missing; object keys are server-generated.
- No secret is logged; logs are UTC structured key=value with redaction.
- Background cleanup settings:
  - `maintenance.interval_seconds` (default 900; `0` disables)
  - `maintenance.orphan_media_age_seconds` (default 86400)
  - `maintenance.batch_size` (default 100)

The maintenance thread runs once at startup and then on the configured
interval. It deletes expired sessions and active media that has no
`note_media` reference and is older than the grace period. Failed storage
deletes stay in `deleting` state and are retried in a later pass. See
`docs/adr/0008-background-maintenance.md`.

## Local MySQL (user-local, port 3307)

The Phase 1 environment uses MySQL extracted under `.deps` (no sudo) with data
under `.deps/mysql-data`. Start it with:

```bash
cd /home/land/lllttt/bbrpc
DATADIR="$PWD/.deps/mysql-data"
LD_LIBRARY_PATH="$PWD/.deps/prefix/lib" .deps/root/usr/sbin/mysqld \
  --no-defaults --daemonize --user=land \
  --basedir="$PWD/.deps/root/usr" --datadir="$DATADIR" \
  --port=3307 --bind-address=127.0.0.1 \
  --socket="$DATADIR/mysql.sock" --pid-file="$DATADIR/mysqld.pid" \
  --log-error="$DATADIR/error.log" --mysqlx=0 --secure-file-priv="$DATADIR"
```

Stop gracefully:

```bash
kill -TERM "$(cat .deps/mysql-data/mysqld.pid)"
```

Integration tests read `IMAGENOTE_TEST_MYSQL_{HOST,PORT,DATABASE,USER,PASSWORD}`
and Redis tests use 127.0.0.1:6379. `.deps/mysql-data/test.env` and `test.cnf`
contain the local password and are gitignored; `source .deps/mysql-data/test.env`
without printing it. Never commit these files or paste passwords into issues.

## Migrations

```bash
source ./env.sh
export IMAGENOTE_MYSQL_PASSWORD='...'
./build/backend/tools/imagenote_migrate --config=config/imagenote.conf \
  --migrations_dir=migrations --command=status
./build/backend/tools/imagenote_migrate --config=config/imagenote.conf \
  --migrations_dir=migrations --command=up
```

Phase 2 has `0002_identity_users.up.sql` and `0003_identity_sessions.up.sql`;
Phase 3 adds `0004_media_objects.up.sql`; Phase 4 adds `notes` and
`note_media` (`0005`/`0006`); Phase 5 adds `comments` and `note_likes`
(`0007`/`0008`); Phase 7 adds `0009_media_storage_integrity.up.sql`; Phase 8 adds
`0010_note_view_count.up.sql`. Unit/integration fixtures live under
`tests/fixtures/migrations`.

## Smoke and integration

```bash
source ./env.sh
./scripts/smoke_phase1.sh
. ./.deps/mysql-data/test.env
ctest --test-dir build --output-on-failure -L mysql
ctest --test-dir build --output-on-failure -L redis
```

`smoke_phase1.sh` deliberately points MySQL/Redis at unused ports, so `readyz`
must be 503 while `healthz` stays 200. To verify readiness with live services,
use a config with the local 3307/6379 endpoints and expect 200.

With the local MySQL/Redis services running and `.deps/mysql-data/test.env`
available, run the full Identity and Media API flows:

```bash
./scripts/smoke_identity.sh
./scripts/smoke_media.sh
./scripts/smoke_note.sh
./scripts/smoke_interaction.sh
```

Check the ranking read model against the running backend:

```bash
curl -fsS 'http://127.0.0.1:8080/api/v1/rankings?sort=likes&limit=6'
curl -fsS 'http://127.0.0.1:8080/api/v1/rankings?sort=views&limit=6'
```

A successful note-detail read increments `view_count`; rankings are sorted from
MySQL aggregates and are not cached. `scripts/smoke_note.sh` also asserts the
detail increment, the likes/views ranking response and cursor pagination.

The full `/rankings` page uses the same endpoint with `limit=20` and follows the
returned `next_cursor`:

```bash
curl -fsS 'http://127.0.0.1:8080/api/v1/rankings?sort=views&limit=20'
# copy data.next_cursor, then:
curl -fsS -G 'http://127.0.0.1:8080/api/v1/rankings' \
  --data-urlencode 'sort=views' --data-urlencode 'limit=20' \
  --data-urlencode 'cursor=<next_cursor>'
```

## Vue frontend (Phase 6)

The frontend uses Vue 3, TypeScript, Vite, Vue Router and Pinia. It expects the
bRPC HTTP gateway on `http://127.0.0.1:8080` and proxies `/api` from the Vite
dev server (port `5173`). See `frontend/README.md` for the full command list.

```bash
cd frontend
npm install
npm run dev          # http://127.0.0.1:5173
npm run typecheck
npm test
npm run build
```

In development the Vite server also serves uploaded objects from
`../var/uploads` (override with `IMAGENOTE_UPLOAD_ROOT`). Set
`storage.public_base_url=http://127.0.0.1:5173/uploads` in the local
`config/imagenote.conf` so returned image URLs load through that middleware.
For any deployed environment, point `storage.public_base_url` at the Nginx
origin and serve `/uploads/*` from `storage.root`; do not route image bytes
through bRPC. `npm run build` writes `frontend/dist`; the example Nginx config
expects it at `/srv/imagenote/frontend` and applies SPA history fallback.

Access tokens are kept in `sessionStorage` for Phase 6. This is an explicit
trade-off: it avoids CSRF-prone ambient cookies but is readable by injected
scripts, so the frontend never renders untrusted HTML. See
`docs/adr/0006-frontend-token-storage.md`.

## Performance, backups and monitoring

See `docs/runbooks/operations.md` for:

- `scripts/load_test.py` API load scenarios
- `scripts/mysql_bench.sh` notes-query benchmark
- `scripts/soak_test.sh` soak profile
- `scripts/health_snapshot.sh` operational snapshot
- `scripts/backup.sh` / `scripts/restore.sh` backup and restore drill

## Troubleshooting

- `libbrpc.so: cannot open shared object file`: the binary needs the build
  RUNPATH or `LD_LIBRARY_PATH="$BRPC_LIB:$BRPC_DEPS/lib"`.
- `protoc: libprotoc.so.23 not found`: source `env.sh` before building.
- MySQL 1045: set `IMAGENOTE_MYSQL_PASSWORD` from `.deps/mysql-data/test.env`;
  do not put it in the config file.
- `readyz` 503: check MySQL on 3307 and Redis on 6379, or intentionally expect
  degradation in the smoke test.
- `http_demo` remains independent: run `cd http_demo && ./test_smoke.sh`; do not
  add it to the root build.

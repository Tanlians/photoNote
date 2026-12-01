# Development runbook

## Build and unit tests

```bash
cd /home/land/lllttt/imagenote_phase1
source ./env.sh
./scripts/build.sh
./scripts/test_unit.sh
```

## Run the server

```bash
source ./env.sh
cp config/imagenote.conf.example /tmp/imagenote.conf   # adjust ports/root
export IMAGENOTE_MYSQL_PASSWORD='...'                 # if needed
./build/backend/app/imagenote_server --config=/tmp/imagenote.conf
```

Default routes:

- `GET /healthz` (liveness, no dependencies)
- `GET /readyz` (MySQL/Redis probes; 503 when unavailable)
- main-port `/status` is a normal 404; brpc built-ins live on `internal_port`.
- `--show_version` prints the version.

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

## Local MySQL (user-local, port 3307)

The Phase 1 environment uses MySQL extracted under `.deps` (no sudo) with data
under `.deps/mysql-data`. Start it with:

```bash
cd /home/land/lllttt/imagenote_phase1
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

Phase 1 has no business migration files. Unit/integration fixtures live under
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

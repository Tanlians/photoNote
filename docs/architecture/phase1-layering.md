# Phase 1 layering and lifecycle

## Scope

Phase 1 is the layered infrastructure skeleton for ImageNote. It contains no
Identity/Media/Note/Interaction business modules yet; those arrive in Phase 2+.
`http_demo/` remains an independent reference example and is not part of the
root build.

## Dependency direction

```text
Delivery (HTTP) ──> Shared
       ↑
App (Composition Root) ──> Platform ──> Shared
       │                        │
       └──> Delivery            └──> brpc MySQL/Redis, OpenSSL, POSIX FS
```

- `backend/shared/`: `Result`/`Status`/`Error`, `ObjectKey`, ports (`IClock`,
  `IRandom`, `ICache`, `IObjectStorage`), `ILogger`, `RequestContext`, request
  ids. No bRPC/MySQL/Redis/filesystem implementation dependencies.
- `backend/platform/`: configuration, structured logging/redaction, bounded
  task executor, system clock, OpenSSL random/SHA-256, bRPC MySQL client,
  bRPC Redis cache, local atomic object storage, migration runner.
- `backend/delivery/http/`: transport-neutral `GatewayCore` + `Router` + JSON
  envelope, and the thin bRPC `GatewayService` adapter.
- `backend/app/`: `ServerConfig`, `Application` composition root, `main`.
  This is the only place that wires platform and delivery together.
- `backend/tools/`: `imagenote_migrate` CLI.

Rules:

- Delivery does not include platform MySQL/Redis/storage headers. Health checks
  use injected `ReadinessProbe` callbacks.
- Domain code (Phase 2+) must not include bRPC, MySQL, Redis, RapidJSON, Nginx,
  or filesystem implementation headers.
- Infrastructure implements ports; it does not own business rules.
- `http_demo/` is not a production gateway and must not be extended.

## Concurrency

- brpc MySQL and Redis calls use brpc channels; they are bthread-friendly and
  have explicit timeouts/`max_retry=0`.
- `LocalFileStorage` performs blocking file I/O on its own bounded
  `TaskExecutor` worker threads. Callbacks run on those workers and must be
  safe off the bthread path.
- `TaskExecutor` has a fixed worker count and bounded queue. Queue-full and
  shutdown paths return errors instead of blocking.
- No blocking `std::condition_variable::wait` is used on bthread workers for
  database/cache access.

## MySQL specifics

- brpc's MySQL client does not support `connection_type=single`; configuration
  accepts `pooled` only.
- Prepared statements validate the parameter count before binding. Values are
  copied out of `MysqlResponse` before it is destroyed.
- Migrations hold `GET_LOCK` on a pinned pooled `MysqlTransaction` session;
  schema/table work uses normal pooled queries. DDL is not executed on the
  pinned transaction socket.

## Lifecycle

`main` loads config and constructs `StructuredLogger`, then
`Application::Create`:

```text
Application
  config
  logger (reference)
  SystemClock / OpenSslRandom / RequestIdGenerator
  MySqlClient / RedisCache
  PosixFileSystem -> LocalFileStorage (owns TaskExecutor)
  HealthHandler -> Router -> GatewayCore
  GatewayService* (owned by brpc::Server)
  brpc::Server  (declared last)
```

`Start()` registers `/healthz` and `/readyz`, creates the gateway service and
starts brpc with `internal_port` for built-in `/status`/`/vars`. `Stop()` stops
and joins the server, then shuts down the storage executor. The server is
declared last so it is destroyed before the dependencies it references.

## Testing boundary

- Unit tests do not require MySQL or Redis.
- Redis integration uses the local Redis server.
- MySQL integration uses the local MySQL 8.0.46 test instance and is skipped
  when `IMAGENOTE_TEST_MYSQL_*` is not set.
- `scripts/smoke_phase1.sh` exercises liveness, readiness degradation, request
  ids, 404/405, internal port and graceful shutdown with unreachable services.

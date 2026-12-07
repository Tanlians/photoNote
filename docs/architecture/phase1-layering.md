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

## Phase 2 Identity boundary

Identity is the first business module and follows the same rule:

```text
backend/modules/identity/domain       -> shared only
backend/modules/identity/ports        -> domain + shared
backend/modules/identity/application  -> domain + ports
backend/modules/identity/infrastructure -> application + platform
backend/modules/identity/delivery/http  -> application + delivery
backend/app                             -> composition root only
```

`delivery/http` supplies request body/JSON parsing and the auth hook; it does
not query MySQL/Redis or contain Identity business rules. Password hashing runs
on the bounded hash `TaskExecutor`; the waiting request is suspended with
`TaskExecutor::RunAndWait` rather than a `std::condition_variable` on a bthread.

## Phase 3 Media boundary

```text
media/domain       -> shared only
media/ports        -> domain + shared
media/application  -> domain + ports
media/infrastructure -> application + platform (MySQL, LocalFileStorage)
media/delivery/http  -> application + delivery
```

The delivery layer parses multipart and maps DTOs only. Storage keys are
generated in the application; client filenames never become paths. Image
binaries are written by the platform storage executor and served by Nginx, not
by bRPC. `PutObjectAndWait`/`DeleteObjectAndWait` bridge the async storage
callback with bthread-aware waiting.

## Phase 4 Note boundary

```text
note/domain       -> shared only
note/ports        -> domain + shared
note/application  -> domain + ports
note/infrastructure -> application + platform + Media application query
note/delivery/http  -> application + delivery
```

Note does not access Media repositories directly. It validates media IDs via
`IMediaLookup` implemented by `MediaLookupAdapter` over Media's public
`GetMediaReference` query. Media deletion asks Note's
`IMediaReferenceChecker` adapter before touching storage or metadata. Note
create/update/delete keep note and `note_media` in one MySQL transaction; list
ordering uses `(created_at, id)` keyset cursors.

## Phase 5 Interaction boundary

```text
interaction/domain       -> shared only
interaction/ports        -> domain + shared
interaction/application  -> domain + ports
interaction/infrastructure -> application + platform + Note application query
interaction/delivery/http  -> application + delivery
```

Interaction checks Note existence through `INoteLookup`, implemented by
`NoteLookupAdapter` over Note's public `GetNoteReference` query. It never
accesses Note repositories. Comments and likes are MySQL-authoritative; likes
use the composite primary key and idempotent insert/delete. Note deletion
cascades `comments` and `note_likes`.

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

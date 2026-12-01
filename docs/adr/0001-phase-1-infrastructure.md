# ADR 0001: Phase 1 infrastructure and toolchain decisions

- Status: Accepted (2026-11-30)
- Context: Phase 0 audit found no ImageNote business code, only a bRPC HTTP demo
  and planning docs; no Git repository; no MySQL client/server; missing
  GoogleTest/clang-format.

## Decisions

1. **Repository root**: `/home/land/lllttt/imagenote_phase1` is the repository root, with
   `CLAUDE.md`/`CLAUDE_CODE_PLAN.md` at the root. `http_demo/` stays as an
   independent reference and is not part of the root CMake build.
2. **No pre-existing starter**: Phase 1 is a new layered skeleton. The audit's
   “old starter gaps” did not exist to migrate.
3. **brpc MySQL client** (`brpc/policy/mysql/`) is used instead of
   libmysqlclient. It is bthread-native and supports prepared statements,
   pooled connections and transactions. **`connection_type=single` is not
   supported.**
4. **brpc Redis client** (`brpc/redis.h`) is used instead of hiredis. It is
   bthread-native with pooled connections.
5. **brpc vendored RapidJSON** (`butil::rapidjson`) is used behind the internal
   `JsonObject` wrapper; no new JSON dependency.
6. **GoogleTest 1.11 and clang-format 14** are installed user-local from Ubuntu
   debs under `.deps`; no system install or network FetchContent.
7. **MySQL 8.0.46** is run user-local on 127.0.0.1:3307 from extracted debs;
   Redis is the existing local server.
8. **Migration locking**: `GET_LOCK` runs on a pinned pooled
   `MysqlTransaction` session; DDL/DML and `schema_migrations` inserts run on
   normal pooled connections. DDL is not executed on the transaction socket
   (spike showed timeout).
9. **Composition root**: `Application` owns infrastructure; `brpc::Server` is
   declared last and owns `GatewayService`; storage shuts down after server
   stop.
10. **JSON/HTTP envelope**: `{code,message,data,request_id}`; internal
    `Error.detail` never serialized; request ids validated or generated; 404/405
    return JSON; main `/status` is a 404, built-ins use `internal_port`.

## Rejected alternatives

- libmysqlclient + condition_variable pool: adds system dependency and risks
  blocking bthread workers.
- hiredis: brpc Redis is already available and bthread-native.
- `connection_type=single` for migrations: rejected by brpc at runtime.
- DDL on a transaction socket: observed timeout.
- FetchContent/network dependency download: not reproducible on this host.
- Microservices/Kubernetes/sharding/message broker: not required at this scale.
- Rewriting/expanding `http_demo`: wrong boundary; production gateway is new.

## Consequences

- Positive: no new system libraries for MySQL/Redis/JSON; bthread-friendly
  infrastructure; clear ports; reproducible user-local baseline.
- Negative/risks: brpc policy-level MySQL API is less stable than a public
  client; protobuf 3.12.4 is old; dependency setup is host-specific; MySQL is a
  development instance, not production; Phase 1 has no auth/TLS/rate limiting.
- Follow-up: revisit MySQL/Redis client choices and protobuf upgrade; add
  Nginx/TLS, auth, limits, observability and backup drills in later phases.

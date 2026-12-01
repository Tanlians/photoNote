# PHASE_1_REPORT — Phase 1 delivery record

- Date: 2026-11-30
- Branch: `feature/phase-1`
- Status: **Phase 1 complete for the planned infrastructure scope.**
- Baseline: `8db713b` (existing docs + `http_demo`); implementation commits listed below.

## 1. Delivered scope

- **Engineering baseline**: Git repository and `.gitignore`, C++17 root CMake, RPATH for local brpc/deps, `-Wall -Wextra -Wpedantic -Werror` for project targets, CTest, GoogleTest 1.11, clang-format 14, build/test/format scripts.
- **Shared contracts**: `Result`/`Status`/`Error`, `ObjectKey`, `IClock`/`IRandom`/`ICache`/`IObjectStorage`, `ILogger`, `RequestContext`, `RequestIdGenerator`.
- **Platform**:
  - `key=value` config loader (env-only MySQL password; Redis AUTH rejected in Phase 1).
  - UTC structured logger with field redaction and control-character escaping.
  - Bounded `TaskExecutor`.
  - OpenSSL random/SHA-256 and system clock.
  - brpc MySQL client: prepared statements, parameter validation, typed result copying, transactions, safe error mapping.
  - brpc Redis cache: `SETEX/GET/DEL/PING`, prefix/validation, error degradation.
  - Atomic `LocalFileStorage`: random keys, size limit, temp+fsync+rename, failure cleanup, bounded executor.
  - Versioned migration scanner/runner + `imagenote_migrate`; pinned `GET_LOCK` session + pooled DDL/DML; checksum immutability.
- **Delivery**: router, nested JSON object/envelope, error-to-HTTP mapping, transport-neutral `GatewayCore`, health handlers, thin brpc `GatewayService` adapter.
- **App**: `Application` composition root, server config, `imagenote_server`, `/healthz`, `/readyz`, request ids, 404/405 JSON, internal_port built-ins, graceful shutdown.
- **Docs**: architecture, error contract, migrations, toolchain/development runbooks, ADR; `CLAUDE.md` and `CLAUDE_CODE_PLAN.md` moved to the repository root.

No Identity/Media/Note/Interaction business modules, business tables, `/api/v1` business endpoints, Vue frontend, Nginx, auth, or upload API were added. Phase 1 is infrastructure only.

## 2. Verification actually run

Commands were run from `/home/land/lllttt/imagenote_phase1` with `env.sh` sourced; MySQL tests also sourced `.deps/mysql-data/test.env`.

| Check | Command | Actual result |
|---|---|---|
| Clean build | `rm -rf build && ./scripts/build.sh` | **exit 0**; 81 targets; **0 warnings, 0 errors** |
| Unit tests | `ctest --test-dir build -L unit` | **19/19 CTest targets passed**, 0 failed |
| MySQL integration | `ctest --test-dir build -L mysql` | **2/2 passed** (mysql client + migration store), 0 failed |
| Redis integration | `ctest --test-dir build -L redis` | **1/1 passed**, 0 failed |
| HTTP smoke | `./scripts/smoke_phase1.sh` | **PASS** — health, readiness 503, request id echo/generation, 404/405, main `/status` 404, internal `/status` 200, SIGTERM shutdown, no password in log |
| Live readiness | server with real MySQL 3307 + Redis 6379 | `health=200`, `ready=200`; checks mysql/redis `ok` |
| Format | `./scripts/format_check.sh` | **passed for 97 files** |
| `http_demo` regression | `cd http_demo && ./test_smoke.sh` | **PASS**; demo unchanged and independent |
| Migration CLI | `imagenote_migrate --command=status` with example config | **exit 0**, `applied=0 pending=0` |
| Storage stress | `local_file_storage_test --gtest_repeat=20` | **20/20 iterations passed** |

Notes:

- MySQL/Redis tests run against the local user-local services (MySQL 8.0.46 on 127.0.0.1:3307, Redis on 6379).
- The smoke test intentionally points at unreachable MySQL/Redis ports so readiness degradation is deterministic.
- No test result here was fabricated; failing paths encountered during development (MySQL `connection_type=single` unsupported, DDL-on-transaction timeout, duplicate fixture names, storage random thread-safety) were fixed and retested.

## 3. Environment

- Ubuntu 22.04.5, GCC 11.4.0, CMake 3.22.1, Ninja 1.10.1.
- brpc 1.18.0, Protobuf 3.12.4, gflags 2.2.2, LevelDB 1.23, OpenSSL 3.0.2.
- GoogleTest 1.11.0, clang-format 14.0.0 (user-local under `.deps/prefix`).
- Redis 8.0.6; MySQL 8.0.46 user-local on 3307.
- brpc MySQL client: `connection_type=pooled` only; migration lock uses a pinned pooled transaction socket.
- Build RPATH includes `$BRPC_LIB` and `.deps/prefix/lib`; `env.sh` alone does not put `BRPC_LIB` on `LD_LIBRARY_PATH`.

## 4. Commit history

```text
8db713b chore: import existing ImageNote planning baseline
94e7f4c chore: establish Phase 1 build and test baseline
0ae3894 docs: refine phase 1 plan with validated MySQL findings
a7f7286 fix: scope format check to project sources
40cc562 feat(shared): add result, object key and request id contracts
0090bed feat(platform): add configuration, logging and crypto primitives
c12a6fe feat(platform): add bounded task executor
4152f05 feat(delivery): add http router, json envelope and gateway core
8929a63 feat(platform): add brpc mysql client wrapper
442b2d6 feat(platform): add versioned migration runner and CLI
3e2d1f5 feat(platform): add brpc redis cache adapter
f84d7ad feat(platform): add atomic local object storage
ae8a26c feat(app): wire phase 1 server and migrator
758b15c docs: phase 1 delivery notes
```

`758b15c` also moves `CLAUDE.md`/`CLAUDE_CODE_PLAN.md` to the repository root.

## 5. Known limitations and remaining risks

- **No business functionality yet.** Phase 2 must add Identity application/domain/repositories and `users`/`user_sessions` migrations.
- **MySQL/Redis are development services**, not production HA. MySQL is user-local; Redis is the existing local server. No backup/restore drill has been performed.
- **brpc MySQL policy API** (`brpc/policy/mysql/`) is less stable than a public client API; it is wrapped behind `IMySqlClient` so it can be replaced.
- **Protobuf 3.12.4** is old; plan an upgrade separately.
- **Dependency setup is host-specific**: brpc/leveldb/protobuf/gflags/GTest/clang-format are user-local and gitignored; a new machine needs the documented bootstrap. No CI is configured.
- **No auth, TLS, rate limiting, CORS, upload limits, or Nginx** yet; do not expose the Phase 1 server publicly.
- **Single-node** deployment remains a single point of failure; off-machine backups are a later-phase gate.
- `http_demo` remains C++14 and independent; it was intentionally not migrated to the root build.
- Root disk space was limited during development (~12GB free at audit time); monitor builds, MySQL data, images and logs.

## 6. Next phase (Phase 2) prerequisites

1. Keep the local MySQL/Redis services healthy and use a dedicated test database/user.
2. Decide password hashing (OpenSSL scrypt/PBKDF2 vs an added Argon2id/bcrypt dependency) and token hashing/rotation policy.
3. Add Identity domain/application/ports, `users`/`user_sessions` migrations, and prepared-statement repositories.
4. Add auth context/middleware to the gateway only after the application contract is stable.
5. Keep OpenAPI/error-contract docs current before frontend work begins.

Phase 1 is ready to hand off; do not start Phase 2 business code until the user confirms the hashing/dependency decisions above.

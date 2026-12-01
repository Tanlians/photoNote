# ImageNote / photoNote — Phase 1

Phase 1 infrastructure for an ImageNote-style image-note community. This stage
contains the layered skeleton and infrastructure only; Identity/Media/Note/
Interaction business modules and the Vue frontend start in later phases.

## Status

Phase 1 is complete and verified:

- Clean build: 81 targets, 0 warning / 0 error.
- Unit tests: 19/19 CTest targets passed.
- Integration: MySQL 2/2, Redis 1/1.
- HTTP smoke, request-id, 404/405, internal port and graceful shutdown: PASS.
- `http_demo` reference regression: PASS.

See [`PHASE_1_REPORT.md`](PHASE_1_REPORT.md) and
[`docs/architecture/phase1-layering.md`](docs/architecture/phase1-layering.md).

## Layout

```text
backend/               shared/platform/delivery/app/tools sources
proto/                 brpc gateway proto
tests/                 unit, integration, fixtures
docs/                  architecture, API, database, runbooks, ADR
config/                example configuration
migrations/            migration conventions (no Phase 1 business SQL)
scripts/               build/test/format/smoke scripts
cmake/                 dependencies, warnings, GoogleTest modules
http_demo/             independent bRPC reference demo (not root-built)
imagenote_claude_code_plan/  audit, Phase 1 plan, start-here notes
CMakeLists.txt
env.sh
AGENTS.md
PHASE_1_REPORT.md
```

## Dependencies

Third-party sources and user-local dependencies are **not committed** to Git.
The build expects these adjacent to the project:

```text
brpc-1.18.0/build/output/{include,lib}   # Apache bRPC 1.18.0
.deps/prefix/{include,lib,bin}           # protobuf 3.12.4, gflags, LevelDB,
                                         # GoogleTest 1.11, clang-format 14, MySQL
```

The local delivery folder prepared on the original host contains `brpc-1.18.0/`
and `.deps/` (including a MySQL data copy) for offline builds; they are ignored
by Git. System dependencies are OpenSSL 3, zlib, pthread and a Redis server
(127.0.0.1:6379); MySQL 8.0.46 binaries/data are in `.deps` in the local folder.

Recorded versions and provisioning notes: [`docs/runbooks/toolchain.md`](docs/runbooks/toolchain.md)
and [`README_build.md`](README_build.md).

## Build and test

```bash
source ./env.sh
./scripts/build.sh
./scripts/test_unit.sh
./scripts/format_check.sh
./scripts/smoke_phase1.sh
```

Integration:

```bash
source ./env.sh
. ./.deps/mysql-data/test.env
ctest --test-dir build --output-on-failure -L redis
ctest --test-dir build --output-on-failure -L mysql
```

`env.sh` sets `BRPC_INCLUDE`, `BRPC_LIB`, `BRPC_DEPS`, `CMAKE_PREFIX_PATH` and
related variables; the root CMake bakes both `BRPC_LIB` and `.deps/prefix/lib`
into RUNPATH. A fresh clone must provision the dependencies above first.

## Run

```bash
source ./env.sh
export IMAGENOTE_MYSQL_PASSWORD='...'
./build/backend/app/imagenote_server --config=config/imagenote.conf.example
```

- `GET /healthz` — liveness
- `GET /readyz` — MySQL/Redis readiness
- brpc built-ins (`/status`) are on `internal_port` (8081 in the example).
- Passwords come only from `IMAGENOTE_MYSQL_PASSWORD`; never store them in the
  configuration file or logs.

## Phase 2 prerequisites

Identity/domain/repositories and `users`/`user_sessions` migrations are next.
Confirm password hashing (OpenSSL scrypt/PBKDF2 vs an added Argon2id/bcrypt
dependency) before implementing authentication.

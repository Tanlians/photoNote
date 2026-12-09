# AGENTS.md — ImageNote engineering baseline

Repository-wide notes for automated agents and contributors. See
`CLAUDE.md` and `imagenote_claude_code_plan/PHASE_1_PLAN.md` for architecture
rules and task scope.

## Prerequisites

- GCC 11+, CMake 3.22+, Ninja, Bash.
- Source `env.sh` before building or running tests. It exports `BRPC_INCLUDE`,
  `BRPC_LIB`, `BRPC_DEPS`, `CMAKE_PREFIX_PATH`, `PKG_CONFIG_PATH`, and
  `LD_LIBRARY_PATH`.
- brpc 1.18.0 and the user-local dependency prefix (`.deps/prefix`: protobuf,
  GoogleTest 1.11, gflags, leveldb) are external to this repository. They are
  gitignored, must not be committed, and must not be patched here. No
  FetchContent or network downloads are used.

## Commands

```bash
source ./env.sh

./scripts/build.sh                 # cmake configure (Ninja, RelWithDebInfo) + build
./scripts/test_unit.sh             # ctest -L unit
./scripts/test_integration.sh      # ctest -L integration
./scripts/smoke_phase1.sh          # health/readiness/404/405/internal port
./scripts/smoke_identity.sh        # local MySQL/Redis; full Identity API flow
./scripts/smoke_media.sh           # local MySQL/Redis; multipart upload/get/delete
./scripts/smoke_note.sh            # local MySQL/Redis; note CRUD/cursor/media/views/ranking pages
./scripts/smoke_interaction.sh     # local MySQL/Redis; comments/likes/cascade
./scripts/format_check.sh          # clang-format --dry-run --Werror; exits 2 if unavailable
./scripts/start_all.sh             # start MySQL, Redis, backend and Vite
./scripts/start_all.sh --with-nginx  # Vite + Nginx (both :5173 and :8088 exposed)
./scripts/start_all.sh --nginx-only  # Nginx only; no Vite on :5173
./scripts/start_nginx.sh           # user-local Nginx only; backend must be ready
./scripts/stop_nginx.sh            # stop the local Nginx
./scripts/stop_all.sh              # stop the stack; --keep-deps keeps MySQL/Redis
./scripts/health_snapshot.sh       # health, bRPC, MySQL, Redis and host snapshot
./scripts/load_test.py             # HTTP load test (read/me/detail/interactions/upload)
./scripts/mysql_bench.sh           # notes-list query benchmark via mysqlslap
./scripts/soak_test.sh             # 4-hour soak profile with RSS/socket samples
./scripts/backup.sh                # MySQL dump + uploads archive + checksums
./scripts/restore.sh --from DIR --yes  # destructive restore drill
./scripts/media_storage_tool.py check  # DB vs storage integrity
./scripts/media_storage_tool.py migrate-keys [--apply]
./scripts/media_storage_tool.py backfill-checksums [--apply]

cd frontend
npm install
npm run typecheck                  # vue-tsc --noEmit
npm test                           # Vitest
npm run build                      # typecheck + Vite production build
```

Identity settings: `config/identity.conf` (optional; defaults are used when
absent). MySQL/Redis local test services are documented in
`docs/runbooks/development.md`; never print or commit the test password.

`start_all.sh` reuses MySQL/Redis when their ports are already listening,
builds the backend when sources are newer than the binary, installs frontend
dependencies when missing, and stores PID files/logs under `var/run/imagenote`
and `var/log/imagenote`. `stop_all.sh` stops tracked app processes and the
user-local MySQL; a Redis instance controlled by `redis-server.service` cannot
be stopped without sudo and is reported explicitly.

Direct equivalents:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
ctest --test-dir build --output-on-failure -L unit
```

## Rules

- C++17 only (`CMAKE_CXX_STANDARD 17`, extensions off).
- Project targets use `imagenote_enable_warnings()`: `-Wall -Wextra -Wpedantic
  -Werror` on GNU/Clang. Third-party includes are imported as SYSTEM and are
  not subject to project warnings.
- `http_demo/` is an independent reference demo. It is not part of the root
  CMake build and must not be modified or used as the business gateway.
  Build it separately from `http_demo/` with its own CMakeLists.txt if needed.
- Tests are registered with CTest; unit tests carry the `unit` label and
  integration tests the `integration` label.
- Identity SQL must use bound parameters through `IMySqlClient::Execute`;
  password hashing runs on the bounded hash executor, not directly on a bthread.
- Media uploads are multipart with one `file` part. Image binaries are written
  by `LocalFileStorage` and served by Nginx from `/uploads/*`; never stream
  them through bRPC. Validate magic bytes, MIME and filename extension.
- `server.max_body_size` must exceed the image limit plus multipart overhead
  (example config uses 12 MiB; image max is 10 MiB).
- Notes use keyset pagination on `(created_at, id)`; never add OFFSET-based
  pagination. Note mutations must stay in Note application use cases and MySQL
  transactions. Media referenced by `note_media` cannot be deleted (409).
- View counting belongs to the Note application detail use case and must remain
  best-effort (`view_count = view_count + 1`); a counter failure must not turn a
  readable note into an error. Rankings are a keyset-paginated read model in the
  Note repository/application layer, backed by MySQL aggregates and
  `notes.view_count`. The cursor carries `(sort, score, created_at, id)` and must
  match the requested sort; never add OFFSET pagination. Do not put ranking SQL
  or sort/cursor parsing in the HTTP handler beyond DTO validation.
- Frontend image browsing stays plain-text and static-URL based: the lightbox
  renders `<img>` from `/uploads/*`, supports keyboard/escape navigation, locks
  body scroll only while open, and downloads through the same blob helper as the
  grid. Do not route image bytes through bRPC.
- The home page keeps `?rank=views` in the URL and stores the ranking tab, feed
  page count and scroll position in `sessionStorage`; returning from a note must
  restore that entry point after the feed pages have reloaded. The full
  `/rankings` page follows the same rule with `?sort=` and `next_cursor`
  pagination. Keep the App RouterView keyed by `route.path` (not
  `route.fullPath`) so changing a ranking query does not remount/refetch the
  whole page.
- Interaction checks Note existence through the Note application query port.
  Comment content is plain text; likes use the unique `(user_id, note_id)` key
  and are idempotent. Deleting a note cascades comments/likes.
- Login rate limiting uses the atomic `ICache::Increment` port and fails
  closed when Redis is unavailable. Keep the limiter in the Identity
  application path, not in HTTP handlers.
- Maintenance runs on one dedicated thread: expired sessions plus orphan media
  older than the configured grace period. Media cleanup must claim rows with
  the atomic unreferenced check, delete storage, then delete metadata; leave
  failed rows in `deleting` state for retry. It must never delete referenced or
  recent media.
- The Vue client lives in `frontend/`; API access goes through `src/api/` and
  the uniform envelope/error contract. Keep user text as plain text: no
  `v-html`. Bearer tokens stay in `sessionStorage` per
  `docs/adr/0006-frontend-token-storage.md`; evaluate HttpOnly cookies before
  changing the backend auth contract.
- Vite proxies `/api` to the bRPC gateway and serves `/uploads/*` from the
  local storage root only in development. Production images go through Nginx;
  do not route them through bRPC or the Vite dev middleware.
- Performance-sensitive list queries must batch-load related rows; do not add
  per-item MySQL queries on a page. The notes list uses one `IN (...)` query for
  `note_media`; keep that property when changing list repositories.
- Media object keys may carry one of `jpg/png/gif/webp`; new uploads must set
  `sha256` and `storage_schema_version=2`. Do not put image bytes in MySQL.
  Use `scripts/media_storage_tool.py check` before/after storage migrations.
- Backups combine a consistent MySQL dump and a separate uploads archive.
  Restore is destructive and requires `--yes`; verify `SHA256SUMS` first.
  Load-test results are local baselines, not capacity promises.
- Do not commit build outputs, `frontend/node_modules`, `frontend/dist`,
  `.deps/`, brpc sources, logs, uploads, `var/backups`, or secrets. Do not claim
  a build or test passed without running it.

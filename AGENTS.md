# AGENTS.md — ImageNote engineering baseline

Repository-wide notes for automated agents and contributors. See
`imagenote_claude_code_plan/CLAUDE.md` and `imagenote_claude_code_plan/PHASE_1_PLAN.md`
for architecture rules and task scope.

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
./scripts/test_integration.sh      # ctest -L integration (none yet)
./scripts/format_check.sh          # clang-format --dry-run --Werror; exits 2 if unavailable
```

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
- Do not commit build outputs, `.deps/`, brpc sources, logs, uploads, or
  secrets. Do not claim a build or test passed without running it.

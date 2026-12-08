# Toolchain and dependency baseline

Verified on 2026-11-30.

| Component | Version | Source |
|---|---|---|
| OS | Ubuntu 22.04.5 LTS | host |
| Compiler | GCC/G++ 11.4.0 | system |
| CMake | 3.22.1 | system |
| Ninja | 1.10.1 | system |
| Apache bRPC | 1.18.0 | `brpc-1.18.0/` source build |
| Protobuf / protoc | 3.12.4 | `.deps/prefix` (Ubuntu deb, user-local) |
| gflags | 2.2.2 | `.deps/prefix` |
| LevelDB | 1.23 | `.deps/prefix` |
| OpenSSL | 3.0.2 | system |
| GoogleTest | 1.11.0 | `.deps/prefix` (prebuilt static libs) |
| clang-format | 14.0.0 | `.deps/prefix` |
| Redis | 8.0.6 (`/usr/local`) / 8.6.2 package | system |
| MySQL | 8.0.46 | user-local `.deps/root/usr`, port 3307 |
| Node/npm | v24.14.1 / 11.11.0 | system (frontend build/test verified) |

## Environment

`env.sh` exports `BRPC_INCLUDE`, `BRPC_LIB`, `BRPC_DEPS`, `CMAKE_PREFIX_PATH`,
`PKG_CONFIG_PATH`, `PATH`, and `LD_LIBRARY_PATH`. Always:

```bash
cd /home/land/lllttt/bbrpc
source ./env.sh
```

`env.sh` does **not** add `BRPC_LIB` to `LD_LIBRARY_PATH`; the root CMake bakes
both `BRPC_LIB` and `.deps/prefix/lib` into RUNPATH. If you copy the binary out
of the build tree, set:

```bash
export LD_LIBRARY_PATH="$BRPC_LIB:$BRPC_DEPS/lib:$LD_LIBRARY_PATH"
```

## Build and test

```bash
./scripts/build.sh
./scripts/test_unit.sh
. ./.deps/mysql-data/test.env
./scripts/test_integration.sh       # ctest -L integration
./scripts/smoke_phase1.sh
./scripts/format_check.sh
```

Direct:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure -L unit
```

## Known limitations

- Protobuf 3.12.4 is older than current upstream; plan an upgrade separately.
- Dependencies are user-local and not in system directories; a new machine must
  reproduce `.deps` or install system packages. Existing brpc sources and
  `.deps` are gitignored.
- MySQL is a user-local 8.0.46 instance on 127.0.0.1:3307, not a system service.
- Bearer auth, login rate limiting and upload limits are implemented; TLS,
  production CORS policy and HttpOnly cookie/CSRF remain deployment work.
- The root disk had limited free space during Phase 1; monitor build/image/MySQL
  growth and back up databases/images off-machine.

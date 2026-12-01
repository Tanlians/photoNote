# ImageNote Phase 1 实施计划 — 分层骨架与基础设施

> **For agentic workers:** REQUIRED SUB-SKILL: Use `superpowers:subagent-driven-development` (recommended) or `superpowers:executing-plans` to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> **本文件状态：计划待确认。** 截至本文件生成时，未修改任何现有代码、脚本或配置；未进入 Phase 1 实现。等待用户确认第 2 节的决策和第 12 节的执行方式后再开始。

**Goal:** 在不改动现有 `http_demo` 的前提下，从零建立 ImageNote 的 C++17 分层骨架、可替换的 MySQL/Redis/本地文件基础设施、统一错误/配置/日志/request_id、HTTP Gateway 健康检查与统一 JSON 错误信封、迁移工具，并用 GoogleTest/CTest 建立可重复的工程基线。

**Architecture:** 依赖方向固定为 `Delivery -> Application -> Domain`；本阶段尚无业务 Domain/Application，只建立 `shared`（Result/Error/ports/类型）、`platform`（配置、日志、MySQL、Redis、存储、迁移、执行器）、`delivery/http`（路由、JSON、Gateway 适配）、`app`（Composition Root、启动/关闭）。基础设施通过 `shared/ports` 的接口暴露，MySQL/Redis 使用 brpc 1.18.0 自带的 bthread 友好客户端，本地文件使用有界执行器，避免在 bthread worker 上阻塞。

**Tech Stack:** C++17、CMake 3.22、Ninja、Apache bRPC 1.18.0、Protobuf 3.12.4、OpenSSL 3.0.2、brpc 内置 MySQL/Redis 客户端、brpc 内置 RapidJSON（`butil::rapidjson`）、GoogleTest 1.11、CTest、clang-format 14。

---

## 0. 执行摘要与关键假设

### 0.1 默认假设

1. **仓库根目录采用审计报告 12.1 的方案 A**：`/home/land/lllttt/imagenote_phase1/` 为 Git 仓库根，`http_demo/` 保留为参考示例，新代码与 `http_demo/` 同级。本文所有路径均相对该根目录。
   - 若用户选择方案 B（新建 `imagenote/`）或方案 C（当前规划目录为根），任务内容不变，仅需整体替换路径前缀。
2. **Phase 1 包含一个“Phase 1.0 工程基线”**：Git、`.gitignore`、C++17、CTest/GoogleTest、clang-format、根 CMake。审计已确认这些目前缺失；不先补齐，Phase 1 无法满足“可测试、可验收”。
3. **本阶段不实现任何业务功能**：不建 Identity/Media/Note/Interaction 模块，不建 7 张业务表，不实现上传/登录/笔记/评论/点赞 API，不引入 Vue、Nginx、S3、消息队列、微服务。
4. **`http_demo` 原样保留**，不作为业务网关扩展基础；不修改其源码、proto、脚本和 README。

### 0.2 本计划与审计报告的关键技术结论

基于对已安装 bRPC 1.18.0 头文件/示例的实际检查（不是假设）：

| 结论 | 证据 | 对计划的影响 |
|---|---|---|
| brpc 自带 MySQL 客户端，支持 `PROTOCOL_MYSQL`、prepared statement、事务、pooled 连接；**不支持 `connection_type=single`** | `brpc/policy/mysql/mysql.h`、`mysql_statement.h`、`mysql_transaction.h`；`example/mysql_c++/mysql_stmt.cpp` 已用 `NewMysqlStatement` + `AddParam` + `Channel.CallMethod`；本次已用 `g++` 实际链接 `NewMysqlStatement`/`MysqlAuthenticator` 成功（exit 0），并实测 prepared/CRUD/NULL/1062/事务/GET_LOCK 并发 | **不需要安装 libmysqlclient-dev**；MySQL adapter 直接封装 brpc 客户端，天然 bthread 友好。迁移锁使用 pooled `MysqlTransaction` 固定 socket，DDL/DML 走普通 pooled 连接 |
| brpc 自带 Redis 客户端，支持 `PROTOCOL_REDIS` 和 pooled channel | `brpc/redis.h`；`example/redis_c++/redis_cli.cpp` 使用 `brpc::RedisRequest` + `Channel.CallMethod`；本次已实际链接 `RedisRequest` 成功（exit 0） | **不需要 hiredis**；Redis adapter 直接封装 brpc Redis |
| brpc 自带 RapidJSON（命名空间 `butil::rapidjson`） | `butil/third_party/rapidjson/*`、`json2pb/rapidjson.h` | Phase 1 不新增 JSON 依赖；用内部 `JsonObject` 包装隔离 |
| brpc MySQL 客户端支持 NULL 参数（`butil::StringPiece()` 空 data 触发 null mask） | `mysql_command.cpp` 的 `MYSQL_FIELD_TYPE_STRING` 分支与 null mask | `MySqlParam` 可支持 `nullptr`；需集成测试确认 |
| brpc HTTP master service 接管全部 HTTP 请求；`internal_port` 单独暴露内置服务 | `ServerOptions::http_master_service`、`internal_port` 注释 | 主端口只走 Gateway；`/status`、`/vars` 走 internal_port |
| brpc HTTP body 上限由全局 `brpc::FLAGS_max_body_size` 控制，默认 64MB | `brpc/protocol.h`、`protocol.cpp` | 配置中显式设置，Phase 3 上传前再调整 |
| GoogleTest 1.11 可从 apt 下载 deb，含预编译 `libgtest.a`/`libgtest_main.a` 和头文件 | 本次实际 `apt-get download libgtest-dev` 并解包验证 | 不需要 FetchContent/网络构建；用户态解包即可 |

### 0.3 估算

- Phase 1.0 基线：约 0.5–1 人日。
- Phase 1 主体：约 8–12 人日（不含等待 MySQL 安装/权限的时间）。
- 总计：约 10–14 人日，单人。实际以任务验收为准，不以估算承诺工期。

---

## 1. 开发目标与范围

### 1.1 本阶段目标

1. **工程基线**：Git 仓库、`.gitignore`、C++17、根 CMake、编译警告策略、CTest、GoogleTest、clang-format、可复现构建脚本。
2. **Shared 契约**：`Result<T>`/`Status`/`Error`、`ObjectKey`、`IClock`/`IRandom`/`ICache`/`IObjectStorage`、`ILogger`、`RequestContext`、`RequestIdGenerator`。
3. **配置与日志**：`key=value` 配置文件 + 环境变量覆盖；敏感项只从环境变量读取；结构化日志、UTC 时间、request_id、字段脱敏。
4. **MySQL 基础设施**：基于 brpc MySQL 客户端的 `MySqlClient`：prepared statement、参数校验、事务、结果封装、错误映射、连接/超时配置；不拼接用户输入。
5. **Redis 基础设施**：基于 brpc Redis 客户端的 `RedisCache`：`Get/Set/Delete/Ping`、统一 key 前缀、TTL、错误降级。
6. **对象存储**：`IObjectStorage` 异步接口 + `LocalFileStorage`：随机 key、大小上限、原子写入（临时文件 + fsync + rename）、失败清理、路径安全检查、有界执行器。
7. **迁移工具**：版本化 migration 扫描、SHA-256 校验、`schema_migrations` 表、`up`/`status` CLI、MySQL advisory lock、失败不记录。
8. **HTTP Gateway**：可测试的 `GatewayCore`（无 brpc 依赖）+ `GatewayService`（brpc 适配器）；路由、统一 JSON 信封、request_id 注入/回显、404/405/500 映射、访问日志；`/healthz`、`/readyz`；internal_port 暴露 brpc 内置服务。
9. **Composition Root**：依赖装配、生命周期、优雅关闭、启动失败清理；`imagenote_server` 与 `imagenote_migrate` 两个可执行文件。
10. **测试与文档**：单元测试覆盖 shared/config/logging/storage/migration/router/JSON；Redis 集成测试（本机可用）；MySQL 集成测试（需用户提供 Server）；ADR/runbook/API 错误契约/迁移文档。

### 1.2 明确不在本阶段

- 不实现 Identity/Media/Note/Interaction 的 Domain、Application、Repository、API。
- 不创建 `users`、`user_sessions`、`media_objects`、`notes`、`note_media`、`comments`、`note_likes` 业务表。
- 不实现登录、注册、上传、图片 URL、笔记、评论、点赞。
- 不实现 Vue/Vite/TypeScript 前端、Nginx、systemd、TLS、限流、S3、压测、监控大盘、备份。
- 不修改 `http_demo`；不重构 brpc 源码或现有构建环境。
- 不引入 libmysqlclient、hiredis、RapidJSON 外部包、Docker、Kubernetes、消息队列。
- 不实现认证/授权；`RequestContext.user_id` 暂为 `std::nullopt`，由 Phase 2 填充。

### 1.3 阶段出口（一句话）

在无 MySQL/Redis 的情况下，`imagenote_server` 可启动，`/healthz` 返回统一 JSON，`/readyz` 正确返回 503 且不泄漏内部细节；全部 unit tests 通过；本地 Redis 集成测试通过；MySQL 迁移/客户端集成测试在用户提供 Server 后通过；`http_demo` 回归不受影响；代码通过 clang-format 检查。

---

## 2. 前置决策（阻塞项）

| ID | 决策 | 推荐 | 影响 | 阻塞任务 |
|---|---|---|---|---|
| D1 | 仓库根 | **方案 A：`/home/land/lllttt/imagenote_phase1/`** | 所有路径前缀；Git 初始化位置；CLAUDE.md 放置位置 | T1 |
| D2 | MySQL Server 运行方式 | 用户提供 sudo 安装 **MySQL 8.0.46**，或用户态解包并运行，或提供远程实例；**必须可创建测试库/用户** | MySQL 集成测试、迁移验收、Phase 2 前置 | T6.4、T7.5、T11 |
| D3 | GoogleTest 获取 | **用户态解包 `libgtest-dev` 1.11（已验证可下载，含预编译静态库）** | 单元测试/CTest | T1 |
| D4 | clang-format 获取 | 用户态解包 `clang-format-14` + `libclang-cpp14` + `libllvm14`（需用户批准约 100MB 安装量），或用户提供 sudo 安装 | 格式检查；不阻塞功能 | T1、T11 |
| D5 | MySQL 客户端 | **使用 brpc 内置 MySQL 客户端**（不装 libmysqlclient） | 无新增系统库；需 T6 集成 spike 验证 prepared/transaction/pooled 行为 | T6 |
| D6 | Redis 客户端 | **使用 brpc 内置 Redis 客户端**（不装/不用 hiredis） | 无新增依赖；bthread 友好 | T8 |
| D7 | JSON | **使用 brpc 内置 RapidJSON（`butil::rapidjson`）+ 内部 `JsonObject` 包装** | 无新增依赖；包装层隔离内部命名空间 | T5 |
| D8 | 端口 | 新服务默认 `8080`，internal `8081`；`http_demo` 测试用 `18080`；不要同时占用 8080 | 本地运行/冒烟 | T10 |
| D9 | `http_demo` 去留 | **保留为参考，不纳入根构建、不扩展** | 改为根 `CMakeLists.txt` 不 `add_subdirectory(http_demo)`；其独立构建继续可用 | T1 |
| D10 | MySQL 版本 | apt 候选 **8.0.46**；若必须 8.4，需要额外源/二进制 | 迁移 DDL 排序规则、集成测试 | T6/T7 |

> **门禁：** T1 开始前必须确认 D1–D4、D9。T6 开始前必须确认 D5/D10，并实际启动 MySQL；否则 T6/T7 的集成部分标记“未验证”，Phase 1 只能完成单元测试口径，不能进入 Phase 2。

---

## 3. 目录与文件清单

以下路径均相对仓库根（默认 `/home/land/lllttt/imagenote_phase1/`）。

### 3.1 新增目录树

```text
CMakeLists.txt                              # 根构建：C++17、警告、子目标、CTest
cmake/
├── Dependencies.cmake                      # brpc/gflags/protobuf/leveldb/OpenSSL/ZLIB/Threads 导入目标
├── CompilerWarnings.cmake                  # 项目源码 -Wall -Wextra -Wpedantic -Werror；第三方 SYSTEM
└── GoogleTest.cmake                        # 从 .deps/prefix 导入 GTest 1.11（用户态 deb 解包）
.clang-format                               # Google 风格，100 列
.gitignore                                  # 排除 brpc 源码/build、.deps、build、日志、上传、密钥
AGENTS.md                                   # 构建/测试/格式命令与约定
config/
└── imagenote.conf.example                  # 非敏感配置示例；密码只从环境变量读取
scripts/
├── build.sh                                # source env.sh + cmake 配置/构建
├── test_unit.sh                            # ctest -L unit
├── test_integration.sh                     # ctest -L integration（需 MySQL/Redis）
├── format_check.sh                         # clang-format --dry-run --Werror
└── smoke_phase1.sh                         # 启动 server，curl 验证 health/404/405/request_id/internal_port
proto/
└── gateway/
    └── http_gateway.proto                  # 空消息 + HttpGateway.default_method（brpc master service 契约）

backend/
├── CMakeLists.txt                          # add_subdirectory(shared/platform/delivery/app/tools)
├── shared/
│   ├── CMakeLists.txt                      # imagenote_shared STATIC；include root = backend/
│   ├── error.h                             # ErrorCode + Error（public message / internal detail 分离）
│   ├── result.h                            # Result<T> + Status（std::variant，无异常依赖）
│   ├── logging.h                           # LogLevel、LogField、ILogger 接口
│   ├── request_context.h                   # RequestContext（request_id、user_id、client_ip、started_at）
│   ├── observability/
│   │   ├── request_id.h                    # RequestIdGenerator：生成/校验 X-Request-ID
│   │   └── request_id.cpp
│   ├── ports/
│   │   ├── cache.h                         # ICache 端口
│   │   ├── object_storage.h                # IObjectStorage 端口 + StoredObject/ObjectStat
│   │   ├── clock.h                         # IClock 端口
│   │   └── random.h                        # IRandom 端口
│   └── types/
│       ├── object_key.h                    # ObjectKey 值对象：随机生成/解析/相对路径
│       └── object_key.cpp
├── platform/
│   ├── CMakeLists.txt                      # imagenote_platform STATIC
│   ├── config/
│   │   ├── app_config.h                    # Server/MySql/Redis/Storage/Log/AppConfig 结构
│   │   ├── config_loader.h                 # ConfigLoader：文件 + 环境覆盖 + 校验
│   │   └── config_loader.cpp
│   ├── logging/
│   │   ├── logger.h                        # StructuredLogger + ILogSink
│   │   ├── logger.cpp
│   │   ├── redaction.h                     # 敏感 key 判定、值脱敏、换行转义
│   │   └── redaction.cpp
│   ├── executor/
│   │   ├── task_executor.h                 # 有界线程池：Submit/Shutdown/Stats
│   │   └── task_executor.cpp
│   ├── time/
│   │   ├── system_clock.h                  # IClock 的 UTC 实现
│   │   └── system_clock.cpp
│   ├── crypto/
│   │   ├── openssl_random.h                # IRandom 的 OpenSSL RAND_bytes 实现
│   │   ├── openssl_random.cpp
│   │   ├── sha256.h                        # SHA-256 hex（迁移 checksum）
│   │   └── sha256.cpp
│   ├── mysql/
│   │   ├── mysql_types.h                   # MySqlParam/Field/Row/Result
│   │   ├── mysql_client.h                  # IMySqlClient/IMySqlTransaction + brpc 实现
│   │   ├── mysql_client.cpp
│   │   ├── mysql_error_mapper.h            # MySQL errcode -> ErrorCode；不泄漏 SQL
│   │   └── mysql_error_mapper.cpp
│   ├── redis/
│   │   ├── redis_cache.h                   # ICache 的 brpc Redis 实现 + key 前缀
│   │   └── redis_cache.cpp
│   ├── storage/
│   │   ├── file_system.h                   # IFileSystem 低层接口（便于故障注入）
│   │   ├── posix_file_system.h             # open/write/fsync/rename/unlink/stat 实现
│   │   ├── posix_file_system.cpp
│   │   ├── local_file_storage.h            # IObjectStorage 的本地实现
│   │   └── local_file_storage.cpp
│   └── migration/
│       ├── migration.h                     # MigrationFile/AppliedMigration/IMigrationStore
│       ├── migration_scanner.h             # 扫描/排序/校验/checksum
│       ├── migration_scanner.cpp
│       ├── migration_runner.h              # up/status 编排与一致性检查
│       ├── migration_runner.cpp
│       ├── mysql_migration_store.h         # schema_migrations + advisory lock + 单语句执行
│       └── mysql_migration_store.cpp
├── delivery/
│   ├── CMakeLists.txt                      # add_subdirectory(http)
│   └── http/
│       ├── CMakeLists.txt                  # imagenote_delivery_http STATIC
│       ├── http_request.h                  # HttpMethod/HttpRequestContext/HttpResponse（无 brpc）
│       ├── router.h                        # 路由表、:param、404/405
│       ├── router.cpp
│       ├── http_status.h                   # ErrorCode -> HTTP status
│       ├── http_status.cpp
│       ├── json_object.h                   # JSON 对象构造包装（实现用 butil::rapidjson）
│       ├── json_object.cpp
│       ├── json_response.h                 # 统一成功/错误信封
│       ├── json_response.cpp
│       ├── gateway_core.h                  # 无 brpc 的请求处理核心（可单测）
│       ├── gateway_core.cpp
│       ├── gateway_service.h               # brpc master service 适配器
│       ├── gateway_service.cpp
│       └── handlers/
│           ├── health_handler.h            # /healthz、/readyz + 可注入 probes
│           └── health_handler.cpp
├── app/
│   ├── CMakeLists.txt                      # imagenote_app STATIC；server/migrate 可执行文件在根 CMake
│   ├── server_config.h                     # AppConfig -> brpc::ServerOptions；global max_body_size
│   ├── server_config.cpp
│   ├── application.h                       # Composition Root、Start/Stop/Run
│   ├── application.cpp
│   └── main.cpp                            # gflags、配置加载、日志、启动/退出码
└── tools/
    ├── CMakeLists.txt                      # imagenote_migrate 可执行文件
    └── migrate_main.cpp                    # imagenote_migrate：up/status CLI

migrations/
└── README.md                               # 命名/格式/单语句/前向迁移/DDL 注意事项；Phase 1 无业务 SQL

docs/
├── architecture/
│   └── phase1-layering.md                  # 分层、依赖方向、并发/生命周期
├── api/
│   └── error-contract.md                   # 统一 envelope、错误码、HTTP 映射、request_id
├── database/
│   └── migrations.md                       # schema_migrations、文件格式、执行语义
├── runbooks/
│   ├── toolchain.md                        # 版本、环境、构建/测试命令、已知限制
│   └── development.md                      # 本地启动、配置、MySQL/Redis 集成测试
└── adr/
    └── 0001-phase-1-infrastructure.md      # D1–D10 决策记录与替代方案

tests/
├── CMakeLists.txt                          # unit/integration 标签、GTest 注册
├── support/
│   ├── temp_dir.h                          # 临时目录 RAII
│   ├── fake_clock.h                        # 固定时间
│   ├── fake_random.h                       # 确定性字节
│   ├── fake_log_sink.h                     # 捕获日志行
│   ├── fake_file_system.h                  # 故障注入/内存 FS
│   ├── fake_migration_store.h              # 迁移编排测试
│   └── sync_wait.h                         # 异步 storage 回调等待（测试线程安全）
├── unit/
│   ├── smoke/build_smoke_test.cpp          # T1 仅验证 GTest/CTest 链路
│   ├── shared/result_test.cpp
│   ├── shared/object_key_test.cpp
│   ├── shared/request_id_test.cpp
│   ├── config/config_loader_test.cpp
│   ├── logging/logger_test.cpp
│   ├── executor/task_executor_test.cpp
│   ├── mysql/mysql_error_mapper_test.cpp
│   ├── redis/redis_key_test.cpp            # key 前缀/长度/非法字符（无需 Redis）
│   ├── storage/local_file_storage_test.cpp
│   ├── migration/migration_scanner_test.cpp
│   ├── migration/migration_runner_test.cpp
│   ├── delivery/router_test.cpp
│   ├── delivery/json_response_test.cpp
│   ├── delivery/http_status_test.cpp
│   ├── delivery/gateway_core_test.cpp
│   └── app/server_config_test.cpp
├── integration/
│   ├── mysql/mysql_client_integration_test.cpp
│   ├── mysql/migration_store_integration_test.cpp
│   └── redis/redis_cache_integration_test.cpp
└── fixtures/
    └── migrations/
        ├── 0001_test.up.sql                # runner/scanner 测试用最小单语句
        └── 0002_test.up.sql
```

### 3.2 关键文件职责（除测试/文档外的生产文件）

| 文件 | 职责 | 不负责 |
|---|---|---|
| `CMakeLists.txt` | 根工程、C++17、子目录、CTest 开关、sanitizer 选项 | 业务编译逻辑 |
| `cmake/Dependencies.cmake` | 定义 `brpc::brpc`、gflags、protobuf、leveldb、OpenSSL、ZLIB、Threads 导入目标；第三方 include 标为 SYSTEM；设置构建 RPATH 包含 `BRPC_LIB` 与 `.deps/prefix/lib` | 包管理安装 |
| `cmake/CompilerWarnings.cmake` | 项目源码 `-Wall -Wextra -Wpedantic -Werror`；避免把 brpc 头警告当成本项目错误 | 运行时配置 |
| `cmake/GoogleTest.cmake` | 从 `.deps/prefix` 找 GTest 1.11，定义 `GTest::gtest`/`GTest::gtest_main` | 下载网络依赖 |
| `proto/gateway/http_gateway.proto` | 仅空 `HttpRequest`/`HttpResponse` + `default_method`，供 brpc `http_master_service` 使用 | 业务 API 合约 |
| `shared/error.h` | 稳定错误码 + 公开 message/内部 detail 分离 | HTTP 状态码 |
| `shared/result.h` | 值或错误的显式返回，禁止异常穿透业务边界 | 日志/序列化 |
| `shared/logging.h` | `ILogger` 抽象，供 delivery/application 注入 | 具体 sink/格式化 |
| `shared/request_context.h` | 请求级上下文（request_id、user_id、client_ip、started_at） | 认证 |
| `shared/observability/request_id.*` | 32 hex 生成、入站 header 校验 | 读取 brpc Controller |
| `shared/ports/cache.h` | 缓存端口；实现必须 bthread 友好或异步 | Redis 细节 |
| `shared/ports/object_storage.h` | 对象存储端口（异步 Put/Delete/Stat） | 文件系统细节 |
| `shared/ports/clock.h` | 可注入时间，测试可确定化 | 时区展示 |
| `shared/ports/random.h` | 可注入随机字节，测试可确定化 | 密码学策略 |
| `shared/types/object_key.*` | 严格 key 格式、随机生成、相对路径；拒绝穿越 | 文件 IO |
| `platform/config/app_config.h` | 所有配置结构及默认值 | 解析/环境变量 |
| `platform/config/config_loader.*` | key=value 解析、环境覆盖、范围校验、未知 key 拒绝；密码只从环境读取 | 业务配置 |
| `platform/logging/logger.*` | 级别过滤、UTC 时间、线程安全、字段格式化、调用 redaction | 日志聚合 |
| `platform/logging/redaction.*` | 敏感 key 集合、值掩码、换行/控制字符转义 | 业务审计 |
| `platform/executor/task_executor.*` | 固定线程 + 有界队列；满/停止时拒绝；Shutdown 可等待 | 业务任务调度 |
| `platform/time/system_clock.*` | UTC `system_clock` 实现 | 本地时区 |
| `platform/crypto/openssl_random.*` | `RAND_bytes` 包装为 `IRandom` | Token 策略 |
| `platform/crypto/sha256.*` | OpenSSL EVP SHA-256 hex | 密码哈希 |
| `platform/mysql/mysql_types.h` | 参数 variant、字段/行/结果（值复制，避免 brpc arena 生命周期问题） | SQL |
| `platform/mysql/mysql_client.*` | brpc MySQL Channel、prepared statement 缓存、参数数量校验、事务、Ping；只允许 `?` 参数化 | 业务 SQL |
| `platform/mysql/mysql_error_mapper.*` | MySQL errcode -> `ErrorCode`；客户端只看到安全 message | 重试策略 |
| `platform/redis/redis_cache.*` | brpc Redis Channel、命令组件化、前缀、TTL、Ping、错误降级 | 业务缓存策略 |
| `platform/storage/file_system.h` | 低层文件操作接口，便于故障注入 | 路径策略 |
| `platform/storage/posix_file_system.*` | POSIX open/write/fsync/rename/unlink/stat/mkdir | 业务 key |
| `platform/storage/local_file_storage.*` | 大小校验、临时文件、原子 rename、失败清理、root 校验、异步回调 | 元数据/URL 路由 |
| `platform/migration/migration.h` | 迁移文件/已应用记录/存储接口 | SQL 执行细节 |
| `platform/migration/migration_scanner.*` | 文件名/版本/duplicate/symlink/checksum 校验与排序 | 数据库连接 |
| `platform/migration/migration_runner.*` | 已应用/待应用对比、checksum 一致性、按序执行、锁 | 文件解析 |
| `platform/migration/mysql_migration_store.*` | `schema_migrations` DDL/DML、GET_LOCK、单语句执行、事务 | 业务表 |
| `delivery/http/http_request.h` | `HttpMethod`、`HttpRequestContext`、`HttpResponse`，不依赖 brpc | 协议解析 |
| `delivery/http/router.*` | 方法+路径匹配、`:param`、404/405 与 Allow | 业务处理 |
| `delivery/http/http_status.*` | `ErrorCode` -> HTTP 状态 | 错误文案 |
| `delivery/http/json_object.*` | 安全 JSON 构造（转义、UTF-8、类型） | 请求反序列化 |
| `delivery/http/json_response.*` | 统一 `{code,message,data,request_id}` 信封 | 业务 DTO |
| `delivery/http/gateway_core.*` | request_id、路由、异常兜底、错误映射、访问日志；无 brpc | brpc 生命周期 |
| `delivery/http/gateway_service.*` | brpc Controller/HTTP header 与 `GatewayCore` 的适配；ClosureGuard | 业务逻辑 |
| `delivery/http/handlers/health_handler.*` | `/healthz` 与 `/readyz`；probes 可注入 | MySQL/Redis 具体实现 |
| `app/server_config.*` | `AppConfig` -> `brpc::ServerOptions`；设置 `brpc::FLAGS_max_body_size` | 业务装配 |
| `app/application.*` | Composition Root：构造/启动/停止依赖；路由注册；server 生命周期 | 业务规则 |
| `app/main.cpp` | gflags、配置加载、日志初始化、退出码 | 业务处理 |
| `backend/tools/migrate_main.cpp` | `imagenote_migrate` CLI：`up`/`status`；pooled 锁会话（固定 socket）+ 普通 pooled 工作查询 | 服务启动 |

---

## 4. 分层与模块依赖关系

### 4.1 目标依赖方向

```text
┌──────────────────────────────────────────────────────────────┐
│ Delivery: HTTP Gateway Service + GatewayCore + Router/JSON   │
│ 依赖 shared；不 include platform/mysql、platform/redis、       │
│ 不直接访问 brpc MySQL/Redis 细节                              │
└───────────────────────────┬──────────────────────────────────┘
                            │ 只调用 Handler / probes（std::function）
                            v
┌──────────────────────────────────────────────────────────────┐
│ App: Composition Root / ServerConfig / main                   │
│ 唯一允许同时依赖 platform + delivery + shared 的地方          │
└───────────────┬──────────────────────────────┬───────────────┘
                │                              │
                v                              v
┌──────────────────────────────┐   ┌──────────────────────────────┐
│ Platform: config/logging/    │   │ Shared: Result/Error/types/  │
│ executor/mysql/redis/storage/│──>│ ports/ILogger/RequestContext │
│ migration/crypto/time        │   │ （无 brpc/MySQL/Redis/FS）    │
└──────────────────────────────┘   └──────────────────────────────┘
```

- **Domain 尚未存在**；Phase 1 不创建空业务模块。Phase 2 起新增 `backend/modules/identity/...`，其依赖只能指向 `shared`，不能指向 `platform` 具体实现。
- `shared` 不含任何 bRPC、MySQL、Redis、文件系统实现头文件；`ObjectKey` 只做字符串校验。
- `platform` 实现 `shared/ports` 的接口；MySQL/Redis 使用 brpc 客户端属于 infrastructure 细节，不外泄。
- `delivery` 不 include `brpc/policy/mysql`、`brpc/redis.h`；健康检查通过 `ReadinessProbe` 回调注入，避免 delivery -> platform 依赖。
- `app` 是唯一 Composition Root；不允许其他文件直接 `new` 基础设施或读环境变量。
- 禁止循环 include；每个公共头只暴露必要类型，使用前向声明。

### 4.2 CMake target 依赖图

```text
imagenote_shared (STATIC)
    ↑
imagenote_platform (STATIC) ──> brpc::brpc, OpenSSL::Crypto, Threads
    ↑
imagenote_app (STATIC) ──> imagenote_platform, imagenote_delivery_http, imagenote_shared
    ↑
imagenote_server (EXECUTABLE) ──> imagenote_app, gflags, brpc::brpc, protobuf, ...

imagenote_gateway_proto (STATIC, generated)
    ↑
imagenote_delivery_http (STATIC) ──> imagenote_shared, imagenote_gateway_proto, brpc::brpc
    ↑
imagenote_app

imagenote_migrate (EXECUTABLE) ──> imagenote_platform, gflags
tests/unit/* ──> 被测 target + GTest::gtest_main
tests/integration/* ──> 被测 target + GTest::gtest_main
```

- `imagenote_shared` 不链接 brpc；只使用标准库。
- `imagenote_platform` 不链接 `imagenote_delivery_http`。
- `imagenote_delivery_http` 不链接 `imagenote_platform`。
- `imagenote_app` 负责把两侧接起来。
- `http_demo` **不加入根构建**，保持独立 `http_demo/build.sh` 可用。

### 4.3 运行时装配与生命周期

```text
main
 └─ ConfigLoader::LoadFromFile -> AppConfig
     └─ StructuredLogger (stderr, UTC, redaction)
         └─ Application::Create(config, logger)
             ├─ SystemClock / OpenSslRandom
             ├─ MySqlClient        (Channel.Init；惰性连接)
             ├─ RedisCache         (Channel.Init；惰性连接)
             ├─ LocalFileStorage   (校验 root、创建 .tmp、启动有界执行器)
             ├─ Router + HealthHandler (probes: mysql.Ping / redis.Ping)
             ├─ GatewayCore
             ├─ GatewayService     (new；交给 brpc Server 拥有)
             └─ brpc::Server       (Start；internal_port 暴露内置服务)
```

生命周期规则：

- `Application` 成员声明顺序：`server_` **最后**声明，保证析构时 server 先销毁；server 拥有 `GatewayService`，因此 service/core/router/handler 必须在 server 之后销毁。`PosixFileSystem` 必须在 `LocalFileStorage` 之前声明，保证 storage 使用期间 fs 存活。
- `Application::Stop()` 显式调用 `server_.Stop(0)` + `server_.Join()`，再 `LocalFileStorage::Shutdown()`（等待/拒绝队列），最后释放依赖。
- `Application::Create()` 失败时返回 `Result` 并清理已创建对象；不允许半初始化进程继续运行。
- `brpc::ServerOptions::http_master_service` 是 raw pointer，Server 析构时 delete；`GatewayService` 只 new 一次，禁止 unique_ptr 双重释放。`server_.Start()` 失败时由 server 析构负责 delete，Application 不再手动 delete。

### 4.4 并发与 bthread 规则

- **MySQL/Redis**：使用 brpc Channel 的同步 `CallMethod`；在 bthread 中会 yield worker，不是阻塞 OS 线程；配置短超时（MySQL 默认 1s、Redis 默认 200ms），`max_retry=0` 或有限值。禁止在 bthread 上使用 `std::condition_variable::wait`。
- **本地文件**：`LocalFileStorage` 的 Put/Delete/Stat 在内部 `TaskExecutor` 线程执行阻塞文件 IO；回调在 executor 线程触发。调用方不得假设回调在 bthread 上。
- **迁移工具**：独立进程、主线程运行，允许阻塞；brpc MySQL **不支持 `connection_type=single`**（已实测）。使用 pooled Channel + 一个 `MysqlTransaction` 固定 socket 作为锁会话执行 `GET_LOCK`/`RELEASE_LOCK`；迁移 SQL 与 `schema_migrations` 记录走普通 pooled 连接。锁会话与工作连接分离，锁仍由同一 MySQL session 持有。
- **有界性**：`TaskExecutor` 固定 worker + 有界 queue；队列满返回错误，不无限堆积。MySQL/Redis 连接由 brpc Channel 的 pooled 连接管理，设置超时与最大重试。
- **禁止**：在 Domain/Application（未来）中直接起 thread、直接 sleep、无界队列、无超时网络调用。

---

## 5. 核心接口契约

以下签名是实现目标；具体实现需按 TDD 任务补全。所有类型位于 `namespace imagenote` 下对应子命名空间。

### 5.1 Result / Status / Error

```cpp
// backend/shared/error.h
enum class ErrorCode : int {
  kOk = 0,
  kInvalidArgument = 1001,
  kUnauthenticated = 1002,
  kPermissionDenied = 1003,
  kNotFound = 1004,
  kConflict = 1005,
  kRateLimited = 1006,
  kResourceExhausted = 1007,
  kUnavailable = 1008,
  kInternal = 1009,
};

struct Error {
  ErrorCode code = ErrorCode::kInternal;
  std::string message;   // 可安全返回客户端
  std::string detail;    // 仅日志，禁止序列化
  std::string request_id;
};

// backend/shared/result.h
template <typename T>
class Result {
 public:
  static Result Ok(T value);
  static Result Err(Error error);
  bool ok() const;
  const T& value() const &;
  T&& value() &&;
  const Error& error() const;
 private:
  std::variant<T, Error> value_;
};

class Status {
 public:
  static Status Ok();
  static Status Err(Error error);
  bool ok() const;
  const Error& error() const;
 private:
  std::optional<Error> error_;
};
```

规则：错误必须带 `ErrorCode`；`message` 是稳定、可展示的文案；`detail` 可含内部上下文但绝不进入 JSON/日志以外的响应；`Result` 不使用异常表达业务失败。

### 5.2 配置

```cpp
struct ServerConfig {
  uint16_t port = 8080;
  int internal_port = 8081;          // -1 关闭；示例开启
  int num_threads = 0;               // 0 = brpc 默认
  int max_concurrency = 0;           // 0 = 不限；生产需设上限
  int idle_timeout_sec = 60;
  uint64_t max_body_size = 1 << 20;  // Phase 1 JSON 1MB；Phase 3 上传前调整
  std::string pid_file;
};

struct MySqlConfig {
  std::string host = "127.0.0.1";
  uint16_t port = 3306;
  std::string database;
  std::string user;
  std::string password;              // 仅环境变量
  std::string connection_type = "pooled";
  int timeout_ms = 1000;
  int connect_timeout_ms = 1000;
  std::string charset = "utf8mb4_general_ci";
};

struct RedisConfig {
  std::string host = "127.0.0.1";
  uint16_t port = 6379;
  std::string password;              // 仅环境变量；Phase 1 必须为空，AUTH 方案待 T8 验证
  int timeout_ms = 200;
  int connect_timeout_ms = 500;
  std::string key_prefix = "imagenote:dev:";
};

struct StorageConfig {
  std::filesystem::path root = "./var/uploads";
  std::string public_base_url = "http://127.0.0.1:8080/uploads";
  uint64_t max_object_bytes = 10 * 1024 * 1024;
  size_t worker_threads = 2;
  size_t queue_capacity = 64;
};

struct LogConfig {
  LogLevel level = LogLevel::kInfo;
  std::string sink = "stderr";
};

struct AppConfig {
  ServerConfig server;
  MySqlConfig mysql;
  RedisConfig redis;
  StorageConfig storage;
  LogConfig log;
};

using EnvLookup = std::function<std::optional<std::string>(std::string_view)>;

class ConfigLoader {
 public:
  static Result<AppConfig> LoadFromFile(const std::filesystem::path& path,
                                        const EnvLookup& env);
};
```

`ConfigLoader::LoadFromFile(path, env)`：

- 解析 `key=value`，`#` 注释，去除首尾空白；重复 key 报错；未知 key 报错（防拼写错误）。
- 环境变量覆盖：`IMAGENOTE_MYSQL_PASSWORD`、`IMAGENOTE_REDIS_PASSWORD`；**密码不允许出现在配置文件**（出现则报错），避免误提交。
- 校验：端口 1–65535；超时 1–30000ms；worker 1–8；queue 1–4096；max_object 1B–100MB；public_base_url 以 `http://`/`https://` 开头；log level 合法；storage root 非空。

### 5.3 日志、请求上下文、RequestId

```cpp
enum class LogLevel { kDebug, kInfo, kWarn, kError };
struct LogField { std::string key; std::string value; };

class ILogger {
 public:
  virtual ~ILogger() = default;
  virtual bool Enabled(LogLevel level) const = 0;
  virtual void Log(LogLevel level, std::string_view event,
                   std::initializer_list<LogField> fields = {}) = 0;
};

struct RequestContext {
  std::string request_id;
  std::optional<uint64_t> user_id;
  std::string client_ip;
  std::chrono::system_clock::time_point started_at;
};

class IClock {
 public:
  virtual ~IClock() = default;
  virtual std::chrono::system_clock::time_point Now() const = 0;  // UTC
};

class IRandom {
 public:
  virtual ~IRandom() = default;
  virtual Result<std::string> Bytes(size_t count) = 0;            // 二进制
};

class RequestIdGenerator {
 public:
  explicit RequestIdGenerator(IRandom& random);
  std::string Generate();                                  // 16 字节 -> 32 hex
  static bool IsValid(std::string_view candidate);         // [A-Za-z0-9._-]{1,64}
};
```

日志格式（示例）：

```text
2026-11-30T17:00:00.123Z level=info event=http_request method=GET path=/healthz status=200 latency_ms=1 request_id=abc...
```

- UTC（`gmtime_r`），毫秒精度；一行一条；字段值转义换行/控制字符。
- 敏感 key（`password`、`token`、`authorization`、`cookie`、`secret`、`session`、`set-cookie`）值统一 `***`；不记录请求体、响应体、上传内容。
- 测试用 `FakeLogSink` 捕获行并断言脱敏。

### 5.4 ICache

```cpp
class ICache {
 public:
  virtual ~ICache() = default;
  virtual Result<std::optional<std::string>> Get(std::string_view key) = 0;
  virtual Status Set(std::string_view key, std::string_view value,
                     std::chrono::seconds ttl) = 0;
  virtual Status Delete(std::string_view key) = 0;
  virtual Status Ping() = 0;
};
```

```cpp
class RedisCache : public ICache {
 public:
  static Result<std::unique_ptr<RedisCache>> Create(
      const RedisConfig& config, ILogger& logger);
  // ICache 实现...
  static Result<std::string> BuildKey(std::string_view prefix,
                                      std::string_view logical_key);
};
```

- `RedisCache` 使用 `brpc::Channel`（`PROTOCOL_REDIS`、`pooled`、timeout）和 `RedisRequest::AddCommandByComponents`，避免格式串注入。
- 统一前缀：`config.key_prefix + logical_key`；业务 key 由调用方提供，禁止包含空格/控制字符；长度上限 256。
- `Get` 的 nil -> `std::nullopt`；Redis 不可用 -> `Error{kUnavailable}`，由调用方决定是否降级。缓存失败不得导致业务数据错误。
- `Ping` 使用 `PING`，用于 `/readyz`。
- Phase 1 不实现 Redis AUTH/DB 选择：`password` 必须为空；若未来需要，先验证 brpc pooled 连接下的 AUTH 方案再启用。

### 5.4.1 TaskExecutor

```cpp
class TaskExecutor {
 public:
  TaskExecutor(size_t workers, size_t queue_capacity);
  ~TaskExecutor();                       // 调用 Shutdown
  bool Submit(std::function<void()> task);  // 队列满/已停止 -> false
  void Shutdown();                       // 拒绝新任务，排空/结束 worker
  struct Stats { uint64_t submitted = 0, completed = 0, rejected = 0; };
  Stats GetStats() const;
};
```

- worker 使用 `std::thread` + `std::condition_variable`；这些线程不是 bthread，允许阻塞等待。
- 队列严格有界；`Submit` 在满时立即返回 false，调用方映射为 `kResourceExhausted`。
- `Shutdown` 幂等；析构不得在回调中死锁。

### 5.5 IObjectStorage

```cpp
class ObjectKey {
 public:
  static Result<ObjectKey> Parse(std::string_view text);
  static Result<ObjectKey> Generate(IRandom& random);
  const std::string& value() const;  // "aa/bb/<28hex>"（总 16 字节 -> 32 hex）
};
```

```cpp
struct StoredObject { std::string key; std::string url; uint64_t size = 0; };
struct ObjectStat {
  uint64_t size = 0;
  std::chrono::system_clock::time_point modified_at;
};

class IObjectStorage {
 public:
  using PutCallback = std::function<void(Result<StoredObject>)>;
  using DeleteCallback = std::function<void(Status)>;
  using StatCallback = std::function<void(Result<ObjectStat>)>;

  virtual ~IObjectStorage() = default;
  virtual void Put(ObjectKey key, std::string bytes, PutCallback done) = 0;
  virtual void Delete(ObjectKey key, DeleteCallback done) = 0;
  virtual void Stat(ObjectKey key, StatCallback done) = 0;
  virtual std::string PublicUrl(const ObjectKey& key) const = 0;
};
```

- `ObjectKey` 格式：`[a-f0-9]{2}/[a-f0-9]{2}/[a-f0-9]{28}`（16 随机字节 -> 32 hex，前两对做目录分片，剩余 28 hex 作文件名）；只允许小写 hex 与 `/`；拒绝 `..`、反斜杠、NUL、空段、超长。
- `LocalFileStorage`：root 在构造时 `realpath` 且必须是目录；数据大小先校验；写 `.tmp/<random>`，`open(O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC|O_NOFOLLOW, 0600)`，循环 write，`fsync`，`rename` 到最终 key 路径，`fsync` 父目录；任一步失败删除临时文件并回调错误。
- 目标 key 已存在：返回 `kConflict`（不覆盖），随机 key 正常不会冲突。
- 删除幂等：不存在 -> `Status::Ok()`；Stat 不存在 -> `kNotFound`。
- 队列满/已停止 -> `kResourceExhausted`，立即回调一次。
- 回调必须恰好一次；测试覆盖成功、失败、队列满、关闭。

```cpp
struct FileStat {
  uint64_t size = 0;
  std::chrono::system_clock::time_point modified_at;
};

class IFileSystem {  // 低层 POSIX 抽象，测试可注入故障
 public:
  virtual ~IFileSystem() = default;
  virtual Result<int> OpenExclusive(const std::filesystem::path& path, int mode) = 0;
  virtual Status WriteAll(int fd, std::string_view data) = 0;
  virtual Status Fsync(int fd) = 0;
  virtual Status Close(int fd) = 0;
  virtual Status Rename(const std::filesystem::path& from,
                        const std::filesystem::path& to) = 0;
  virtual Status Unlink(const std::filesystem::path& path) = 0;
  virtual Result<FileStat> Stat(const std::filesystem::path& path) = 0;
  virtual Status CreateDirectories(const std::filesystem::path& path, int mode) = 0;
  virtual Status FsyncDirectory(const std::filesystem::path& path) = 0;
  virtual Result<std::filesystem::path> Canonicalize(
      const std::filesystem::path& path) = 0;
};

class LocalFileStorage : public IObjectStorage {
 public:
  static Result<std::unique_ptr<LocalFileStorage>> Create(
      const StorageConfig& config, IFileSystem& fs, IRandom& random,
      ILogger& logger);
  // IObjectStorage 实现...
};
```

### 5.6 MySQL 客户端与事务

```cpp
using MySqlParam = std::variant<std::nullptr_t, int64_t, uint64_t, double, std::string>;

struct MySqlField { std::string name; std::string value; bool is_null = false; };
struct MySqlRow { std::vector<MySqlField> fields; };
struct MySqlResult {
  std::vector<MySqlRow> rows;
  uint64_t affected_rows = 0;
  uint64_t last_insert_id = 0;
};

class IMySqlTransaction {
 public:
  virtual ~IMySqlTransaction() = default;
  virtual Result<MySqlResult> Execute(
      std::string_view sql, const std::vector<MySqlParam>& params) = 0;
  virtual Status Commit() = 0;
  virtual Status Rollback() = 0;
};

class IMySqlClient {
 public:
  virtual ~IMySqlClient() = default;
  // 仅用于受信任的常量 SQL（迁移、SELECT 1）；生产查询必须用 Execute。
  virtual Result<MySqlResult> Query(std::string_view trusted_sql) = 0;
  virtual Result<MySqlResult> Execute(
      std::string_view sql, const std::vector<MySqlParam>& params) = 0;
  virtual Result<std::unique_ptr<IMySqlTransaction>> BeginTransaction(bool read_only) = 0;
  virtual Status Ping() = 0;
};

class MySqlClient : public IMySqlClient {
 public:
  static Result<std::unique_ptr<MySqlClient>> Create(
      const MySqlConfig& config, ILogger& logger);
  // IMySqlClient 实现...
};
```

`MySqlClient` 实现要点：

- 构造：`brpc::ChannelOptions` 设 `PROTOCOL_MYSQL`、`connection_type`、timeout、`max_retry=0`；持有 `std::unique_ptr<brpc::policy::MysqlAuthenticator>`（Channel 不拥有 auth，必须保活）；`Channel.Init(host, port, &options)`。
- `Execute`：按 SQL 缓存 `MysqlStatement`（mutex 保护、上限 128、FIFO 淘汰）；调用前校验 `params.size() == stmt->param_count()`，不匹配返回 `kInvalidArgument`（避免 brpc 内部 `CHECK`）；`MysqlRequest request(stmt.get())`，逐参数 `AddParam`；`nullptr` -> `AddParam(butil::StringPiece())`；`Channel.CallMethod`；检查 `cntl.Failed()` 与 `response.reply(0).is_error()`。
- 结果复制：`MysqlReply::Field::string()` 指向 response/arena，**必须复制为 `std::string`** 后再释放 response。
- 事务：`brpc::NewMysqlTransaction(channel, opts)`；`MysqlRequest(tx.get(), stmt.get())`；`Commit/Rollback` 必须显式调用；失败时记录 detail，禁止返回 SQL 错误给客户端。注意 brpc 事务析构会 `CHECK(rollback())`，因此 wrapper 必须在析构前显式结束事务，并在无法回滚时记录 critical（该路径需集成测试确认）。
- 错误映射：1062 -> `kConflict`；2006/2013/1205/1213 -> `kUnavailable`；1045 -> `kInternal`（不泄漏认证细节）；默认 `kInternal`；`detail` 仅含 errcode/safe 文本。
- 超时/重试：默认不重试，避免非幂等重复；由上层决定。
- `Query` 在 pooled 连接上**不保证会话粘性**；`GET_LOCK` 等依赖同一连接的操作用 `IMySqlTransaction` 绑定的 socket（pooled），不要把 `GET_LOCK` 与 `RELEASE_LOCK` 分派到普通 pooled 查询。
- **字段访问器必须按类型分派**：实测 `BIGINT` 有符号列要用 `sbigint()`，无符号用 `bigint()`，字符串用 `string()`；错误 accessor 会触发 brpc `CHECK` 日志。`MySqlField` 统一复制为 `std::string`，由上层按需解析。
- **参数数量必须先校验**：`MysqlRequest::AddParam` 在参数过多时会 `CHECK`；wrapper 必须在调用前验证 `params.size() == stmt->param_count()`。
- brpc MySQL 不支持 `connection_type=single`；迁移锁会话用 pooled `MysqlTransaction` 固定 socket，DDL/DML 走普通 pooled 连接（实测在事务 socket 上执行 `CREATE TABLE` 会超时）。

### 5.7 HTTP 路由、GatewayCore、JSON 信封

```cpp
enum class HttpMethod { kGet, kPost, kPut, kPatch, kDelete, kHead, kOptions };

struct HttpRequestContext {
  HttpMethod method;
  std::string path;
  std::string query;
  std::map<std::string, std::string> headers;  // 小写 key
  std::string client_ip;
  std::string request_id;
  std::optional<uint64_t> user_id;
};

struct HttpResponse {
  int status = 200;
  std::map<std::string, std::string> headers;  // 小写 key
  std::string body;
};

using Handler = std::function<Status(const HttpRequestContext&, HttpResponse&)>;

struct RouteMatch {
  enum class Kind { kFound, kNotFound, kMethodNotAllowed };
  Kind kind = Kind::kNotFound;
  Handler handler;
  std::map<std::string, std::string> params;
  std::vector<HttpMethod> allowed;
};

class Router {
 public:
  void Add(HttpMethod method, std::string pattern, Handler handler);
  RouteMatch Match(HttpMethod method, std::string_view path) const;
};

class GatewayCore {
 public:
  GatewayCore(const Router& router, RequestIdGenerator& request_ids,
              ILogger& logger, IClock& clock);
  HttpResponse Handle(HttpRequestContext request);
};
```

- 路由支持精确路径与 `:param` 段；`/notes/:id` 这类未来路由可用。Phase 1 只注册 `/healthz`、`/readyz`。
- `GatewayCore::Handle`：读取 `x-request-id`（合法则复用，非法/缺失则生成）；匹配路由；调用 handler；异常 -> `kInternal` 通用文案；错误 -> `JsonResponse::Error`；成功 -> handler 已写 body，core 补公共头；记录访问日志（不记录 query/body）。
- 统一 envelope：

```json
{"code":0,"message":"ok","data":{"status":"ok"},"request_id":"..."}
{"code":1004,"message":"not found","data":null,"request_id":"..."}
```

- 公共响应头：`Content-Type: application/json; charset=utf-8`、`Cache-Control: no-store`、`X-Request-ID`、`X-Content-Type-Options: nosniff`；405 额外 `Allow`。
- `GatewayService`：`brpc::Service` 适配器，`default_method` 中将 `brpc::Controller` 的 method/path/query/header/remote_side 转成 `HttpRequestContext`，调用 `GatewayCore`，写回 status/headers/body；`brpc::ClosureGuard` 保证 done 只执行一次。

```cpp
class JsonObject {
 public:
  JsonObject();
  void AddString(std::string_view key, std::string_view value);
  void AddInt64(std::string_view key, int64_t value);
  void AddBool(std::string_view key, bool value);
  void AddNull(std::string_view key);
  std::string ToString() const;
};

class JsonResponse {
 public:
  static std::string Success(const JsonObject& data, std::string_view request_id);
  static std::string Error(const Error& error, std::string_view request_id);
};
```
- 主端口由 `http_master_service` 接管；`internal_port=8081` 暴露 `/status`、`/vars`。主端口访问 `/status` 返回 404 JSON。

### 5.8 健康检查

```cpp
struct ReadinessProbe {
  std::string name;                 // "mysql" / "redis"
  std::function<Status()> check;    // 由 Composition Root 绑定
};

class HealthHandler {
 public:
  HealthHandler(std::vector<ReadinessProbe> probes, std::string version);
  Status Live(const HttpRequestContext&, HttpResponse&) const;
  Status Ready(const HttpRequestContext&, HttpResponse&) const;
};
```

- `Live`：进程存活即 200，`data={"status":"ok","version":"..."}`。
- `Ready`：依次执行 probes；全部成功 200 `{"status":"ready","checks":{"mysql":"ok","redis":"ok"}}`；任一失败 503 `{"status":"degraded","checks":{"mysql":"unavailable",...}}`，不返回底层错误文本。
- probes 使用各客户端 timeout；总耗时受控。Phase 1 无 MySQL 时 `readyz` 返回 503，这是预期行为。

### 5.9 迁移

```cpp
struct MigrationFile {
  uint64_t version = 0;
  std::string name;
  std::filesystem::path path;
  std::string checksum;  // SHA-256 hex
};

struct AppliedMigration {
  uint64_t version = 0;
  std::string name;
  std::string checksum;
};

class IMigrationStore {
 public:
  virtual ~IMigrationStore() = default;
  virtual Status EnsureSchemaTable() = 0;
  virtual Result<std::vector<AppliedMigration>> ListApplied() = 0;
  virtual Status Apply(const MigrationFile& file, std::string_view sql) = 0;
  virtual Result<bool> TryAcquireLock(std::chrono::seconds timeout) = 0;
  virtual Status ReleaseLock() = 0;
};

class MigrationRunner {
 public:
  MigrationRunner(IMigrationStore& store, ILogger& logger);
  Status Up(const std::filesystem::path& migrations_dir);
  Status Report(const std::filesystem::path& migrations_dir);  // status
};
```

- 文件名：`^([0-9]{4})_([a-z0-9_]+)\.up\.sql$`；版本唯一、递增；拒绝 symlink；文件大小上限 1MB。
- `Up`：EnsureTable -> AcquireLock -> 扫描/对比 -> 校验已应用文件存在且 checksum 未变 -> 按版本执行 pending -> ReleaseLock。已应用版本对应文件缺失或 checksum 改变 -> 失败，不执行任何 pending。
- 每个迁移文件**只允许一条 SQL 语句**（Phase 1 约束）；避免 SQL 拆分器。DDL 在 MySQL 中隐式提交，事务无法完全回滚；因此迁移必须前向、幂等/可修复，失败时停止并保留锁释放。
- `MySqlMigrationStore` 使用一个 pooled `MysqlTransaction` 固定 socket 作为锁会话，执行 prepared `SELECT GET_LOCK(?, ?)` / `SELECT RELEASE_LOCK(?)`；迁移 SQL（单语句）与 `schema_migrations` 记录插入走普通 pooled client；**不在事务 socket 上执行 DDL**（实测会超时）。记录插入用 prepared statement。
- 迁移执行语义：先执行迁移 SQL（DDL 隐式提交），再插入 `schema_migrations` 记录；若记录插入失败，schema 可能已改变，必须人工检查后重跑（迁移文件应幂等/可修复）。advisory lock 防止并发迁移。
- `schema_migrations` 由 `EnsureSchemaTable` 创建；Phase 1 没有业务 migration 文件，`migrations/` 仅 README；测试使用 `tests/fixtures` 临时目录。

---

## 6. 数据库变更与接口变更

### 6.1 新增表：`schema_migrations`（Phase 1 唯一 DDL）

```sql
CREATE TABLE IF NOT EXISTS schema_migrations (
  version      BIGINT UNSIGNED NOT NULL,
  name         VARCHAR(191)    NOT NULL,
  checksum     CHAR(64)        NOT NULL,
  applied_at   TIMESTAMP(6)    NOT NULL DEFAULT CURRENT_TIMESTAMP(6),
  execution_ms INT UNSIGNED    NOT NULL DEFAULT 0,
  PRIMARY KEY (version),
  UNIQUE KEY uk_schema_migrations_name (name)
) ENGINE=InnoDB
  DEFAULT CHARSET=utf8mb4
  COLLATE=utf8mb4_0900_ai_ci;
```

- 目标 MySQL 8.0.46；若最终使用 8.4 也兼容。若必须 5.7，将 collation 改为 `utf8mb4_unicode_ci`（需确认）。
- `checksum` 为迁移文件原始字节的 SHA-256 小写 hex。
- 不创建 `users` 等 7 张业务表；它们分别在 Phase 2–5 通过新 migration 文件加入。

### 6.2 迁移版本规划（仅规划，不执行）

| 版本 | 阶段 | 内容 |
|---|---|---|
| 0001 | Phase 1 | `schema_migrations`（由 store 自动创建，不占 migration 文件） |
| 0002–0003 | Phase 2 | `users`、`user_sessions` |
| 0004 | Phase 3 | `media_objects` |
| 0005–0006 | Phase 4 | `notes`、`note_media` |
| 0007–0008 | Phase 5 | `comments`、`note_likes` |

> 本表用于锁定版本号段，不代表 Phase 1 创建这些表。

### 6.3 接口变更

| 接口 | 变更 | 说明 |
|---|---|---|
| `proto/gateway/http_gateway.proto` | **新增** | 空 `HttpRequest`/`HttpResponse` + `HttpGateway.default_method`；仅 brpc master service 适配，不是业务 API 合约 |
| 现有 `http_demo/demo.proto` | **不修改** | demo 继续独立 |
| 业务 Protobuf | **本阶段不新增** | Phase 2 起按模块新增 |
| 现有数据库 | **不存在** | 无迁移/无表；只新增 `schema_migrations` |
| 配置文件 | **新增格式** | `key=value`；密码只从环境变量 |
| HTTP API | **仅运维端点** | `GET /healthz`、`GET /readyz`；不是计划中的 `/api/v1` 业务 API |

---

## 7. 测试计划与验收标准

### 7.1 单元测试矩阵（无需 MySQL/Redis）

| 测试文件 | 覆盖用例 | 关键断言 |
|---|---|---|
| `tests/unit/shared/result_test.cpp` | `Ok`/`Err`、move-only 值、`Status`、错误码透传 | `ok()`/`value()`/`error()` 正确；不抛异常 |
| `tests/unit/shared/object_key_test.cpp` | 随机生成格式、合法解析、`..`/NUL/反斜杠/大写/超长/空段拒绝、相对路径 | 只接受 `aa/bb/<28hex>`（总 32 hex/16 字节）；拒绝所有穿越输入 |
| `tests/unit/shared/request_id_test.cpp` | 32 hex、合法入站复用、非法入站替换、1 万次唯一 | 格式/字符集/长度；无重复 |
| `tests/unit/config/config_loader_test.cpp` | 默认值、文件解析、注释/空白、环境密码覆盖、重复/未知 key、非法端口/超时/队列、文件内密码拒绝、URL 校验 | 错误码 `kInvalidArgument`；错误信息不含密码 |
| `tests/unit/logging/logger_test.cpp` | 级别过滤、UTC、字段、换行转义、password/token/authorization/cookie 脱敏、4 线程并发无交错 | 捕获行符合格式；敏感值不出现；每行完整 |
| `tests/unit/executor/task_executor_test.cpp` | 执行、并发上限、队列满拒绝、Shutdown 拒绝/排空、Stats | 任务都执行；满时 `Submit=false`；无泄漏/崩溃 |
| `tests/unit/mysql/mysql_error_mapper_test.cpp` | 1062/2006/2013/1205/1213/1045/default | 映射正确；public message 不含 SQL/凭据 |
| `tests/unit/storage/local_file_storage_test.cpp` | Put/Stat/Delete、大小上限、已存在冲突、路径安全、临时文件清理（fake FS 注入失败）、队列满、回调一次、URL | 原子写成功；失败无残留；root 外不可写；删除幂等 |
| `tests/unit/migration/migration_scanner_test.cpp` | 合法文件、排序、重复版本、非法文件名、checksum、symlink、大小上限 | 错误明确；不执行任何 SQL |
| `tests/unit/migration/migration_runner_test.cpp` | 首次应用、重复执行幂等、checksum 变化拒绝、已应用文件缺失拒绝、失败停止、锁失败、记录字段 | 只执行 pending；失败不记录；释放锁 |
| `tests/unit/delivery/router_test.cpp` | 精确匹配、`:param`、404、405 + Allow、大小写/尾斜杠策略 | 匹配结果/允许方法正确 |
| `tests/unit/delivery/json_response_test.cpp` | 成功/错误 envelope、request_id、特殊字符/UTF-8、无 detail、`data:null` | RapidJSON 可解析；字段精确；无内部错误文本 |
| `tests/unit/delivery/http_status_test.cpp` | 所有 `ErrorCode` 映射 | 1001->400、1002->401、1003->403、1004->404、1005->409、1006->429、1007->503、1008->503、1009->500 |
| `tests/unit/delivery/gateway_core_test.cpp` | 入站 request_id 复用/非法替换、404/405、handler 异常、未知路径、公共头、访问日志不含 query | 响应信封/状态/头正确；日志无敏感字段 |
| `tests/unit/app/server_config_test.cpp` | 端口/internal_port/num_threads/max_concurrency/idle_timeout/pid_file/max_body_size 映射 | `brpc::ServerOptions` 字段与全局 flag 正确 |

### 7.2 集成测试矩阵

| 测试文件 | 依赖 | 覆盖用例 | 门禁 |
|---|---|---|---|
| `tests/integration/redis/redis_cache_integration_test.cpp` | 本机 Redis（已运行） | Set/Get/Delete、TTL 过期、nil、前缀隔离、不可用端口 -> `kUnavailable`、并发 8 线程 | 可直接运行 |
| `tests/integration/mysql/mysql_client_integration_test.cpp` | MySQL 8.0.46 测试库 | Ping、prepared insert/select/update、NULL 参数、字符串注入按字面量、事务 commit/rollback、duplicate -> `kConflict`、并发 bthread 查询、超时 | 用户提供 MySQL 后运行 |
| `tests/integration/mysql/migration_store_integration_test.cpp` | MySQL 测试库 | EnsureTable、List、Apply、checksum、GET_LOCK 并发互斥、失败回滚/记录、`status` 输出 | 用户提供 MySQL 后运行 |

- MySQL 测试通过环境变量获取连接信息（示例名：`IMAGENOTE_TEST_MYSQL_HOST/PORT/DATABASE/USER`，密码用 `IMAGENOTE_TEST_MYSQL_PASSWORD`）；**不要把密码写进代码/日志/命令历史**。
- 每个 MySQL 测试使用独立 schema（如 `imagenote_test_<pid>`）或在测试前后清理自己创建的对象；禁止对共享库执行 `DROP DATABASE` 之外的破坏性操作。
- Redis 测试只删除带测试前缀的 key，禁止 `FLUSHALL`。
- 集成测试使用 CTest label `integration`；单元测试 label `unit`。

### 7.3 HTTP/API 冒烟测试

`scripts/smoke_phase1.sh` 执行：

```bash
set -euo pipefail
source "$ROOT/env.sh"
"$ROOT/build/imagenote_server" --config="$TMP/config.conf" >"$TMP/server.log" 2>&1 &
PID=$!
# 等待 /healthz 就绪
curl -fsS "http://127.0.0.1:18082/healthz"
# 1) 200 + code=0 + request_id
# 2) 入站 X-Request-ID 回显
# 3) /readyz 在无 MySQL/Redis 时 503，JSON 不含内部错误文本
# 4) GET /nope -> 404 JSON
# 5) POST /healthz -> 405 JSON + Allow
# 6) GET /status on 18083 -> 200（brpc 内置服务）
# 7) 日志中不出现配置里的测试密码
# 8) kill -TERM，进程退出，无残留
```

预期：上述断言全部通过；`healthz` 不依赖 MySQL/Redis；`readyz` 在服务不可用时返回 503 而不是崩溃或 500。

### 7.4 验收命令与标准

```bash
cd /home/land/lllttt/imagenote_phase1
source ./env.sh

# 1. 干净构建
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DIMAGENOTE_BUILD_TESTS=ON
cmake --build build -j"$(nproc)"

# 2. 单元测试（无需服务）
ctest --test-dir build --output-on-failure -L unit

# 3. 格式检查
./scripts/format_check.sh

# 4. HTTP 冒烟（无需服务；readyz 预期 503）
./scripts/smoke_phase1.sh

# 5. Redis 集成（本机 Redis 已运行）
ctest --test-dir build --output-on-failure -L redis

# 6. MySQL 集成（用户提供 MySQL 后）
ctest --test-dir build --output-on-failure -L mysql

# 7. 现有 demo 回归（不改动其源码）
cd http_demo && ./test_smoke.sh
```

**Phase 1 完成必须满足：**

- [ ] 干净构建 exit 0；项目源码在 `-Werror` 下 0 warning；第三方头 warning 已通过 SYSTEM include 隔离。
- [ ] `ctest -L unit` 全部通过（0 failed）。
- [ ] `clang-format --dry-run --Werror` 对新增 C++ 文件通过。
- [ ] `smoke_phase1.sh` 全部断言通过；`/healthz` 200、`/readyz` 503（无服务）、404/405 JSON、request_id 回显、internal_port `/status` 200、无敏感日志、无残留进程。
- [ ] Redis 集成测试全部通过（本机 Redis 可用）。
- [ ] MySQL 集成测试全部通过（在用户确认 MySQL 后）；未完成前，Phase 1 不能标记“全部验收通过”，只能标记“单元/HTTP/Redis 通过，MySQL 待验证”。
- [ ] `http_demo/test_smoke.sh` 仍 PASS；`http_demo` 源码无改动。
- [ ] 文档齐全：架构、错误契约、迁移、工具链、开发 runbook、ADR。

### 7.5 本计划不声称已执行

本文件是计划，不是执行结果。所有测试结果必须在实现后实际运行并记录；未运行的 MySQL 集成测试必须明确标记“未验证/阻塞”，不得声称通过。

---

## 8. 实施任务顺序（TDD，一次一个可验收增量）

> 每个任务都按“先写失败测试 -> 运行确认失败 -> 最小实现 -> 运行通过 -> 提交”的顺序执行。任务之间保持可编译；不一次性生成全部代码。

### 任务依赖图

```text
T0 决策/ADR
 └─> T1 工程基线
      └─> T2 shared 契约
           ├─> T3 配置/日志/时钟/随机
           │    ├─> T4 TaskExecutor
           │    ├─> T5 HTTP core（router/json/health/gateway core）
           │    ├─> T6 MySQL 客户端 + 集成 spike
           │    │    └─> T7 迁移工具
           │    └─> T8 Redis cache
           │         └─> T9 LocalFileStorage（依赖 T4）
           └─────────────────┐
                             v
                         T10 brpc 适配 + Composition Root + server/migrate 可执行文件
                             └─> T11 文档/格式/全量验收/回归
```

### T0 — 决策确认与 ADR（0.5 天，无代码）

**Files:** `docs/adr/0001-phase-1-infrastructure.md`（T1 创建后写入；T0 仅确认决策）

- [ ] 确认 D1（仓库根）、D2（MySQL Server 方式）、D3（GTest）、D4（clang-format）、D9（demo 去留）。
- [ ] 记录选择、替代方案、影响、回滚方式到 ADR。
- [ ] **验收：** 用户口头/文字确认；没有确认不进入 T1 实现（T1 的文档准备可先做，但不提交业务代码）。

### T1 — 工程基线（0.5–1 天）

**Files:**
- Create: `CMakeLists.txt`、`cmake/Dependencies.cmake`、`cmake/CompilerWarnings.cmake`、`cmake/GoogleTest.cmake`
- Create: `.clang-format`、`.gitignore`、`AGENTS.md`、`scripts/build.sh`、`scripts/test_unit.sh`、`scripts/test_integration.sh`、`scripts/format_check.sh`
- 构建脚本/RPATH 必须确保运行时能找到 `$BRPC_LIB/libbrpc.so` 与 `$BRPC_DEPS/lib/*`（现有 `env.sh` 的 `LD_LIBRARY_PATH` 不含 `BRPC_LIB`）
- Create: `tests/CMakeLists.txt`、`tests/unit/smoke/build_smoke_test.cpp`（仅验证 GTest/CTest 链路）
- Modify: 无现有源码

- [ ] 编写最小 GTest（断言 `1 + 1 == 2`）和 `enable_testing()`。
- [ ] 配置 GTest 1.11（用户态 `.deps/prefix` 头 + `libgtest.a`/`libgtest_main.a`）。
- [ ] `git init`；`.gitignore` 排除 `brpc-1.18.0/`、`brpc-1.18.0.tar.gz`、`.deps/`、`build/`、`**/build/`、`*.log`、`var/uploads/`、`.env`、`*_bundle.zip`。
- [ ] 根 CMake 设 C++17、`CMAKE_EXPORT_COMPILE_COMMANDS ON`；第三方 include 用 SYSTEM。
- [ ] 运行 `./scripts/build.sh`、`ctest -L unit`，确认 1 个 smoke test 通过。
- [ ] 提交 `chore: establish Phase 1 build and test baseline`。
- [ ] **验收：** 干净构建 + ctest 1/1 通过；`http_demo` 独立构建仍可用（不加入根 target）。

### T2 — Shared 契约（0.5–1 天）

**Files:**
- Create: `backend/CMakeLists.txt`、`backend/shared/CMakeLists.txt`
- Create: `backend/shared/error.h`、`result.h`、`logging.h`、`request_context.h`
- Create: `backend/shared/types/object_key.h/.cpp`
- Create: `backend/shared/observability/request_id.h/.cpp`
- Create: `backend/shared/ports/{cache,object_storage,clock,random}.h`
- Create: `tests/support/fake_random.h`（ObjectKey/RequestId 确定性测试）
- Tests: `tests/unit/shared/{result,object_key,request_id}_test.cpp`
- Modify: `CMakeLists.txt`（`imagenote_shared` target、`tests/CMakeLists.txt`）

- [ ] 先写测试：Result/Status、ObjectKey 合法/非法、RequestId 生成/校验/唯一性。
- [ ] 运行测试确认失败（编译/断言）。
- [ ] 实现 header-only Result/Error + ObjectKey + RequestId。
- [ ] 运行 `ctest -L unit` 通过。
- [ ] 提交 `feat(shared): add result, object key and request id contracts`。
- [ ] **验收：** 无 brpc/MySQL/Redis/FS include；ObjectKey 拒绝所有穿越输入；1 万次 ID 无重复。

### T3 — 配置、日志、时钟、随机（1 天）

**Files:**
- Create: `backend/platform/CMakeLists.txt`
- Create: `backend/platform/config/{app_config.h,config_loader.h/.cpp}`
- Create: `backend/platform/logging/{logger,redaction}.h/.cpp`
- Create: `backend/platform/time/system_clock.h/.cpp`
- Create: `backend/platform/crypto/openssl_random.h/.cpp`、`sha256.h/.cpp`
- Create: `config/imagenote.conf.example`
- Create: `tests/support/fake_clock.h`、`tests/support/fake_log_sink.h`（日志确定性/捕获）
- Tests: `tests/unit/config/config_loader_test.cpp`、`tests/unit/logging/logger_test.cpp`
- Modify: CMake targets

- [ ] 先写测试：默认值、解析/覆盖/校验、密码拒绝写文件、脱敏、并发日志、SHA-256 已知向量、UTC 格式。
- [ ] 运行确认失败。
- [ ] 实现 `ConfigLoader`（无外部 parser）、`StructuredLogger`/`Redaction`、`SystemClock`、`OpenSslRandom`、`Sha256`。
- [ ] 运行测试通过；用示例配置启动一个最小日志程序（或在测试中）确认无密码输出。
- [ ] 提交 `feat(platform): add configuration, logging and crypto primitives`。
- [ ] **验收：** 非法配置返回 `kInvalidArgument`；文件出现密码报错；日志行可被测试 sink 解析；日志无线程交错。

### T4 — 有界 TaskExecutor（0.5 天）

**Files:**
- Create: `backend/platform/executor/task_executor.h/.cpp`
- Test: `tests/unit/executor/task_executor_test.cpp`
- Modify: CMake

- [ ] 先写测试：执行全部任务、并发不超过 worker 数、队列满 `Submit=false`、Shutdown 后拒绝、Stats 计数。
- [ ] 运行确认失败。
- [ ] 实现固定线程 + `std::condition_variable`（仅 worker 线程，不在 bthread 上等待）+ 有界 queue。
- [ ] 运行测试通过；ASAN 可选跑一遍。
- [ ] 提交 `feat(platform): add bounded task executor`。
- [ ] **验收：** 任务无丢失/重复；队列满快速失败；Shutdown 可重复调用不崩溃。

### T5 — HTTP Delivery Core（1–1.5 天）

**Files:**
- Create: `proto/gateway/http_gateway.proto`
- Create: `backend/delivery/CMakeLists.txt`、`backend/delivery/http/CMakeLists.txt`
- Create: `backend/delivery/http/{http_request.h,router.h/.cpp,http_status.h/.cpp,json_object.h/.cpp,json_response.h/.cpp,gateway_core.h/.cpp}`
- Create: `backend/delivery/http/handlers/health_handler.h/.cpp`
- Tests: `tests/unit/delivery/{router,json_response,http_status,gateway_core}_test.cpp`（复用 T2/T3 的 fakes）
- Modify: CMake（gateway proto target、delivery target）

- [ ] 先写 Router 测试（精确/`：param`/404/405/Allow）、JSON envelope、HTTP 映射、GatewayCore request_id/异常/日志。
- [ ] 运行确认失败。
- [ ] 实现 Router、JsonObject（`butil::rapidjson`）、JsonResponse、HttpStatus、GatewayCore、HealthHandler（probes 用 std::function）。
- [ ] 运行 `ctest -L unit` 通过。
- [ ] 提交 `feat(delivery): add http router, json envelope and gateway core`。
- [ ] **验收：** delivery 不依赖 brpc MySQL/Redis/platform；JSON 可被 RapidJSON 解析；错误响应不含 detail；405 有 Allow。

### T6 — MySQL 客户端与集成 spike（1.5–2 天）

**Files:**
- Create: `backend/platform/mysql/{mysql_types.h,mysql_client.h/.cpp,mysql_error_mapper.h/.cpp}`
- Tests: `tests/unit/mysql/mysql_error_mapper_test.cpp`
- Integration: `tests/integration/mysql/mysql_client_integration_test.cpp`
- Modify: CMake

- [ ] 先写 error mapper 单元测试（1062/2006/2013/1205/1213/1045/default）；确认失败；实现通过。
- [ ] 写集成测试：Ping、prepared CRUD、NULL、注入字面量、事务 commit/rollback、duplicate、并发、超时。
- [ ] **spike 门禁**：在用户提供的 MySQL 8.0.46 上先跑通 `NewMysqlStatement` + `AddParam` + `Channel.CallMethod` + `NewMysqlTransaction` + pooled 连接；若 brpc 客户端行为不满足（例如 pooled 下 prepared statement 失效），记录 ADR，暂停 T7，向用户报告并选择 libmysqlclient 替代方案（需批准）。
- [ ] 实现 `MySqlClient`（Channel、auth 生命周期、statement cache、参数数量校验、结果复制、事务 wrapper、错误映射）。
- [ ] 运行单元测试通过；MySQL 可用时运行集成测试通过；不可用则标记“未验证”。
- [ ] 提交 `feat(platform): add brpc mysql client wrapper`。
- [ ] **验收：** 无任何用户输入拼接 SQL；参数数量不匹配不触发 brpc CHECK；结果不悬垂；错误不泄漏 SQL/凭据。

### T7 — 迁移工具（1–1.5 天）

**Files:**
- Create: `backend/platform/migration/{migration.h,migration_scanner.h/.cpp,migration_runner.h/.cpp,mysql_migration_store.h/.cpp}`
- Create: `backend/tools/migrate_main.cpp`、`migrations/README.md`
- Tests: `tests/unit/migration/{migration_scanner,migration_runner}_test.cpp`、`tests/support/fake_migration_store.h`、`tests/fixtures/migrations/0001_test.up.sql`、`tests/fixtures/migrations/0002_test.up.sql`
- Integration: `tests/integration/mysql/migration_store_integration_test.cpp`
- Modify: CMake

- [ ] 先写 scanner 测试（命名/排序/重复/checksum/symlink/大小）和 runner 测试（fake store：首次/幂等/变更拒绝/缺失拒绝/失败停止/锁）。
- [ ] 运行确认失败。
- [ ] 实现 scanner + runner + fake store 测试通过。
- [ ] 实现 `MySqlMigrationStore`（EnsureTable、List、Apply、GET_LOCK/RELEASE_LOCK、单连接）和 CLI。
- [ ] MySQL 可用时跑集成测试：创建 `schema_migrations`、应用测试迁移、重复执行、checksum 变化、并发锁；不可用标记未验证。
- [ ] 提交 `feat(platform): add versioned migration runner and CLI`。
- [ ] **验收：** `imagenote_migrate status` 可显示已应用/待应用；`up` 幂等；失败不记录且释放锁；不执行未校验文件。

### T8 — Redis Cache（0.5–1 天）

**Files:**
- Create: `backend/platform/redis/redis_cache.h/.cpp`
- Tests: `tests/unit/redis/redis_key_test.cpp`
- Integration: `tests/integration/redis/redis_cache_integration_test.cpp`
- Modify: CMake

- [ ] 先写集成测试（本机 Redis）：Set/Get/Delete、TTL、nil、前缀、不可用端口、并发。
- [ ] 运行确认失败。
- [ ] 实现 brpc Channel（PROTOCOL_REDIS、pooled、timeout）+ `AddCommandByComponents` + 前缀 + 错误映射。
- [ ] 运行测试通过；确认不 `FLUSHALL`、只删除测试前缀。
- [ ] 提交 `feat(platform): add brpc redis cache adapter`。
- [ ] **验收：** 缓存错误不影响进程；Ping 可用于 readyz；key 有前缀/长度限制；无命令注入。

### T9 — LocalFileStorage（1–1.5 天）

**Files:**
- Create: `backend/platform/storage/{file_system.h,posix_file_system.h/.cpp,local_file_storage.h/.cpp}`
- Tests: `tests/unit/storage/local_file_storage_test.cpp`、`tests/support/{temp_dir.h,fake_file_system.h,sync_wait.h}`
- Modify: CMake

- [ ] 先写测试：Put/Stat/Delete、大小上限、已存在冲突、临时文件清理（注入 write/fsync/rename 失败）、队列满、回调一次、URL、root 校验。
- [ ] 运行确认失败。
- [ ] 实现 `PosixFileSystem`（O_EXCL/O_NOFOLLOW、循环 write、fsync、rename、fsync dir）和 `LocalFileStorage`（TaskExecutor、key 校验、清理、回调）。
- [ ] 运行测试通过；检查临时目录无残留。
- [ ] 提交 `feat(platform): add atomic local object storage`。
- [ ] **验收：** 任何失败路径不留下不可追踪文件；root 外不可访问；异步回调恰好一次。

### T10 — brpc 适配、Composition Root 与可执行文件（1.5 天）

**Files:**
- Create: `backend/delivery/http/{gateway_service.h/.cpp}`
- Create: `backend/app/CMakeLists.txt`、`backend/tools/CMakeLists.txt`
- Create: `backend/app/{server_config.h/.cpp,application.h/.cpp,main.cpp}`
- Create: `scripts/smoke_phase1.sh`
- Tests: `tests/unit/app/server_config_test.cpp`（以及 T5/T6/T8/T9 的集成）
- Modify: CMake（`imagenote_server`、`imagenote_migrate`）

- [ ] 先写 server_config 单元测试（字段/global max_body_size）。
- [ ] 实现 GatewayService（Controller -> HttpRequestContext；HttpResponse -> Controller；ClosureGuard）。
- [ ] 实现 Application：构造依赖、路由注册、probes、server options、Start/Stop/Run；`server_` 最后声明。
- [ ] 实现 main：`--config`、`--version`；加载失败退出 1；启动失败清理；SIGTERM 优雅退出。
- [ ] 实现 migrate CLI：`up`/`status`、pooled 锁会话（固定 `MysqlTransaction` socket）+ 普通 pooled 工作查询、日志不输出密码。
- [ ] 运行 smoke：healthz 200、readyz 503（无服务）、404/405、request_id、internal_port /status、无残留。
- [ ] 提交 `feat(app): wire phase 1 server and migrator`。
- [ ] **验收：** 服务可启动/停止；无 MySQL/Redis 时不崩溃；错误 JSON 统一；internal_port 独立；日志无敏感信息。

### T11 — 文档、格式、全量验收、回归（1 天）

**Files:**
- Create: `docs/architecture/phase1-layering.md`、`docs/api/error-contract.md`、`docs/database/migrations.md`、`docs/runbooks/{toolchain,development}.md`、`docs/adr/0001-phase-1-infrastructure.md`
- Modify: `AGENTS.md`、`README`（如需）、`PROJECT_AUDIT.md`（只追加“Phase 1 实施结果”？建议新建 `PHASE_1_REPORT.md`，不修改审计）
- Tests: 跑全部命令；记录实际输出

- [ ] 写文档（分层、依赖、错误码、迁移格式、工具链、启动、测试、已知限制）。
- [ ] 跑 `scripts/format_check.sh`；修复所有格式问题。
- [ ] 跑干净构建 + `ctest -L unit` + `smoke_phase1.sh` + Redis 集成；MySQL 可用则跑 MySQL 集成；记录结果。
- [ ] 跑 `http_demo/test_smoke.sh` 回归。
- [ ] 检查 `git status` 无未跟踪的 build/敏感文件；提交 `docs: phase 1 delivery notes`。
- [ ] 输出 `PHASE_1_REPORT.md`（实际修改文件、测试命令/结果、未完成/阻塞项、风险、下一步）。
- [ ] **验收：** 第 7.4 节清单逐项有证据；未执行项明确标记“未验证”。

---

## 9. 对现有代码、构建与环境的影响

### 9.1 现有文件影响

| 现有文件/目录 | 影响 | 动作 |
|---|---|---|
| `http_demo/server.cpp` | **无修改** | 保留参考；不纳入根构建 |
| `http_demo/demo.proto`、`CMakeLists.txt`、`build.sh`、`run.sh`、`test_smoke.sh`、`public/index.html` | **无修改** | 独立构建/测试继续可用 |
| `env.sh`、`build_brpc.sh` | **无修改** | 根 CMake 复用 `BRPC_INCLUDE`/`BRPC_LIB`/`BRPC_DEPS` |
| `brpc-1.18.0/`、`.deps/` | **不修改源码** | 仅新增 GTest/clang-format 的解包内容（经批准）；`.deps` 继续被 `.gitignore` 排除 |
| `docs/superpowers/plans|specs` | **无修改** | 新增 `docs/` 子目录并存 |
| `PROJECT_AUDIT.md` | **不修改** | Phase 1 结束另写报告 |
| `CLAUDE.md`、`CLAUDE_CODE_PLAN.md` | **可能移动**（D1） | 仅在用户确认根目录后移动到根；内容不改 |
| 现有数据库/表 | **不存在** | 只新增 `schema_migrations` |
| 现有 HTTP API | **不修改** | demo 的 `/api/hello` 保持；新服务端口/进程独立 |

### 9.2 构建影响

- 新增根 `CMakeLists.txt` 与 `build/`；不覆盖 `http_demo/build/`。
- 新 target 独立命名；不会与 demo 的 `http_demo` target 冲突（demo 不加入根构建）。
- C++17 只影响新 target；`http_demo` 仍为 C++14（未修改）。如果未来统一，另开任务。
- 新依赖：GoogleTest 1.11（用户态）、clang-format 14（用户态，可选）；**不需要 libmysqlclient、hiredis、RapidJSON 外部包**。
- 编译警告：新 target 对项目源码 `-Werror`；brpc/protobuf 头用 SYSTEM include 避免第三方 warning 破坏构建。
- 构建时间/磁盘：新 target 预计数十 MB；brpc 源码树已约 1.5GB，根分区约 12GB 可用，保持 `build/` 可清理并加入 `.gitignore`。

### 9.3 运行时影响

- 新服务默认 `8080`，internal `8081`；demo 默认 `8080`，不要同时启动。冒烟使用 `18082/18083`。
- 新服务需要找到 brpc/gflags/protobuf/leveldb 动态库。注意现有 `env.sh` 的 `LD_LIBRARY_PATH` 只包含 `.deps/prefix/lib`，**不包含** `brpc-1.18.0/build/output/lib`；demo 依赖 CMake 构建 RPATH 才能运行。根 CMake 必须设置 RPATH（或脚本/runbook 明确 `LD_LIBRARY_PATH="$BRPC_LIB:$BRPC_DEPS/lib"`），否则 `libbrpc.so` 会 `not found`（本次链接测试已观察到此现象）。systemd 在后续阶段处理。
- 无 MySQL/Redis 时服务仍可启动：`healthz` 200，`readyz` 503；业务功能尚未接入，不影响。
- 安全边界：Phase 1 只有健康检查端点；无认证/限流/TLS；不得暴露到公网。internal_port 应只监听内网/本机（bRPC 绑定行为需在部署文档中说明）。

---

## 10. 风险与缓解

| 风险 | 概率/影响 | 缓解 |
|---|---|---|
| MySQL Server 不可用（无 sudo/无 Docker） | 高/阻塞集成 | D2 决策；先完成 unit/HTTP/Redis；MySQL 集成测试标记未验证，Phase 2 前必须解决 |
| brpc MySQL 客户端（policy API）在 pooled + prepared + transaction 组合下有缺陷 | 中/高 | T6 spike 先验证；封装 `IMySqlClient` 隔离；失败时可切 libmysqlclient（需批准），不影响上层接口 |
| brpc 事务析构 `CHECK(rollback())` 在网络故障时导致进程退出 | 中/高 | wrapper 显式 Commit/Rollback；失败记录 critical；集成测试覆盖；必要时用单连接 + 原始 `ROLLBACK` 替代（需 ADR） |
| GTest/clang-format 无法安装 | 中/中 | GTest 已验证可 apt 下载；clang-format 需 libllvm 约 100MB；用户批准用户态解包或 sudo 安装；格式检查可延期但不推荐 |
| 异步 storage 回调生命周期/重复回调 | 中/高 | 回调按值捕获、executor Shutdown 排空、测试失败/队列满/关闭路径、ASAN |
| 全局 `FLAGS_max_body_size` 影响测试/其他 server | 低/中 | 只在 `ServerConfig` 启动前设置一次；单元测试不启动 server；smoke 用独立进程 |
| `http_master_service` raw pointer 双重释放 | 低/高 | Server 拥有 service；Application 不 delete；`server_` 最后声明；smoke/ASAN |
| DDL 隐式提交导致 migration 记录不一致 | 中/中 | 每文件单语句、advisory lock、前向迁移、失败停止并文档化；Phase 1 只有 `schema_migrations` |
| 仓库根/文档移动影响 Claude Code 指令加载 | 中/中 | D1 先确认；移动后验证 `CLAUDE.md` 在根；不覆盖用户改动 |
| 磁盘不足（根分区约 80% 使用） | 中/中 | `build/` 放可清理位置；`.gitignore`；监控；图片/MySQL 数据后续独立规划 |
| 无认证的 health/ready 端点被暴露 | 低/中 | 仅运维端点；Nginx/防火墙后续限制；不返回内部细节 |
| 计划范围蔓延（提前做业务） | 中/中 | 严格按 T0–T11；Phase 1 不建业务表/模块；新需求另立阶段 |

---

## 11. 交付物与完成定义

### 11.1 交付物

- 可构建的根工程（C++17、CTest、format）。
- `build/imagenote_server`：健康检查 + 统一错误 + request_id + internal_port。
- `build/imagenote_migrate`：`up`/`status`；`schema_migrations`。
- 单元测试套件、Redis 集成测试、MySQL 集成测试（视 D2）。
- `docs/architecture/phase1-layering.md`、`docs/api/error-contract.md`、`docs/database/migrations.md`、`docs/runbooks/*`、`docs/adr/0001-phase-1-infrastructure.md`。
- `PHASE_1_REPORT.md`：实际修改文件、命令/结果、未验证项、风险、下一阶段建议。

### 11.2 Definition of Done

- 第 7.4 节验收清单全部有实际命令输出/证据。
- 没有未跟踪的构建产物/密钥；`git status` 干净或有明确说明。
- `http_demo` 回归 PASS 且源码无改动。
- 未执行项（尤其 MySQL 集成）明确标注“未验证/阻塞”，不冒充通过。
- 用户确认 Phase 1 结果后，才进入 Phase 2 Identity。

---

## 12. 等待确认

本计划不包含任何代码修改。请确认：

1. **是否接受本计划的范围与任务顺序**（T0–T11，含 Phase 1.0 基线）。
2. **D1–D10 决策**，至少确认：
   - 仓库根（推荐 `/home/land/lllttt/imagenote_phase1/`）；
   - MySQL Server 方式与版本（推荐 8.0.46；无 sudo/Docker，需要你提供方案）；
   - GTest 用户态解包、clang-format 用户态解包（或 sudo 安装）；
   - 同意使用 brpc 内置 MySQL/Redis 客户端与内置 RapidJSON；
   - 同意保留 `http_demo` 不动、不纳入根构建。
3. **执行方式**（确认后选择）：
   - **子代理逐任务执行（推荐）**：每个 T 任务一个 fresh subagent，任务间审查；
   - **当前会话内执行**：按 `superpowers:executing-plans` 分批执行、检查点审查。

**在收到确认前，我不会创建/修改任何代码或安装任何依赖。**

# ImageNote 文件级架构实施计划

> 状态：Phase 2.0 与 Identity 垂直切片已实现（2026-12-07）。基线为当前仓库
> `feature/phase-1` 的 Phase 1 实现。剩余项见文末“实现状态”。
> Phase 3 Media 已实现，见 `docs/architecture/media-implementation-plan.md`。
> Phase 4 Note 已实现，见 `docs/architecture/note-implementation-plan.md`。
> Phase 5 Interaction 已实现，见 `docs/architecture/interaction-implementation-plan.md`。
> Phase 6 Vue 前端已实现，见 `frontend/README.md` 与
> `docs/adr/0006-frontend-token-storage.md`。
> Phase 7 已实现安全与维护切片、notes 列表 N+1 优化、媒体 key/校验和完整性、
> HTTP/MySQL 压测工具、短时负载验证、健康快照、soak 包装脚本及本地备份/恢复
> 演练。长时 soak、Nginx 图片压测、异机备份和 Prometheus/Grafana 仍需目标
> 环境执行。见 `docs/runbooks/operations.md`、`docs/adr/0007-login-rate-limiting.md`、
> `docs/adr/0008-background-maintenance.md` 与
> `docs/adr/0011-media-storage-integrity.md`。
> Phase 8 已实现浏览计数、点赞/浏览排行榜、游标分页的完整榜单页和前端图片灯箱，见
> `docs/adr/0013-note-view-ranking-and-lightbox.md` 与 `docs/api/notes.md`。

## 实现状态（2026-12-07）

已落地：

- ADR 0002、Identity API/schema 文档。
- Delivery：请求 body、JSON reader、PATCH 映射、`requires_auth`、认证短路、
  `session_id`、path params。
- Identity domain/ports/application、MySQL repositories、PBKDF2 hasher、
  secure token generator、Identity config、HTTP handlers/auth middleware。
- `users`/`user_sessions` migrations、Composition Root 装配。
- 单元测试覆盖 domain/application/infrastructure；`identity_repository_integration_test`
  覆盖真实 MySQL CRUD/Session/过期；`smoke_identity.sh` 覆盖完整 HTTP 流程和并发
  重复注册；Phase 1 smoke 不回归。

Phase 7 已完成的安全/维护增量：

- 登录限频：`ICache::Increment` 原子计数 + `CacheLoginRateLimiter`，HTTP 429。
- 过期 Session 定期清理：`CleanupExpiredSessions` + `MaintenanceService`。
- 孤儿图片清理：`CleanupOrphanMedia`，仅删除超过宽限期的无引用图片。
- 媒体完整性：对象 key 带扩展名、SHA-256、存储版本、检查/迁移/回填工具。
- 性能：notes 媒体批量加载、HTTP/MySQL 压测、短时 soak、健康快照。

仍未完成/后续：

- 2–4 小时 soak、Nginx 图片 GET 压测、异机备份恢复、Prometheus/Grafana。
- HttpOnly Cookie/CSRF 与多实例部署。
- 登录不存在用户时的 dummy hash timing 已有实现；后续可补独立 timing 测试。
- 多实例部署时需要共享调度或外部清理任务。

## 0. Phase 2.0 修订：契约与传输层前置能力

Phase 2 开工前先完成以下契约，不得跳过：

- ADR 0002：用户名登录、PBKDF2-HMAC-SHA256、Token/Bearer、Session 生命周期、
  限频延后、独立 Identity 配置。
- `docs/api/identity.md`：6 个 `/api/v1` 接口的请求/响应/错误码。
- `docs/database/identity-schema.md`：`users`、`user_sessions` 及索引。
- Delivery 前置：
  - `HttpRequestContext.body`
  - `GatewayService` 复制 `request_attachment()`
  - `PATCH` 方法映射
  - `JsonReader`（不得让 Identity HTTP 直接依赖 RapidJSON）
  - Route `requires_auth` 元数据 + `GatewayCore` 认证钩子
  - `HttpRequestContext.session_id` / `RequestContext.session_id`
- 认证契约：新增 `AuthenticateSession` application use case，不能由 middleware
  直接查 Session Repository。
- Phase 2 **不做**登录限频/429；Phase 7 在 `ICache` 具备原子操作后再做。

Phase 2.0 的验收：现有 Phase 1 测试不回归；新增 body/JSON/PATCH/auth 路由测试；
Identity 业务实现仍保持未开始状态。

## 1. 目标

在现有 Phase 1 的分层骨架上继续 Phase 2（Identity），并保持：

- `Domain` 不依赖 bRPC/HTTP/MySQL/Redis/JSON/FS。
- `Application` 只依赖 Domain + Ports。
- `Infrastructure` 实现 Ports，才接触 MySQL/Redis/Storage/Platform。
- `Delivery` 只做 HTTP 适配、认证上下文、参数校验、响应编码。
- 模块间只通过公开 Application Facade/Query Ports 交互。
- `app` 是唯一 Composition Root。

---

## 2. 现有架构文件总览

### 2.1 `backend/shared/`：纯契约

| 文件 | 职责 |
|---|---|
| `error.h` | `ErrorCode`、`Error`（message/detail 分离） |
| `result.h` | `Result<T>`、`Status` |
| `logging.h` | `ILogger` 抽象 |
| `request_context.h` | `RequestContext`（request_id/user_id/client_ip/started_at） |
| `observability/request_id.h/.cpp` | request id 生成/校验 |
| `ports/cache.h` | `ICache` |
| `ports/object_storage.h` | `IObjectStorage` + `StoredObject/ObjectStat` |
| `ports/clock.h` | `IClock` |
| `ports/random.h` | `IRandom` |
| `types/object_key.h/.cpp` | 安全对象 key 值对象 |

### 2.2 `backend/platform/`：基础设施实现

| 目录/文件 | 职责 |
|---|---|
| `config/app_config.h` | `AppConfig`、Server/MySQL/Redis/Storage/Log 配置结构 |
| `config/config_loader.h/.cpp` | key=value 解析、环境变量密码、校验 |
| `logging/logger.h/.cpp` | UTC 结构化日志、`ILogSink` |
| `logging/redaction.h/.cpp` | 敏感字段脱敏、控制字符转义 |
| `executor/task_executor.h/.cpp` | 有界线程池，用于阻塞文件/哈希等任务 |
| `time/system_clock.h/.cpp` | `IClock` 实现 |
| `crypto/openssl_random.h/.cpp` | `IRandom` 实现 |
| `crypto/sha256.h/.cpp` | SHA-256 hex |
| `mysql/mysql_types.h` | `MySqlParam/Field/Row/Result` |
| `mysql/mysql_client.h/.cpp` | `IMySqlClient`/`IMySqlTransaction`，brpc MySQL、prepared、事务 |
| `mysql/mysql_error_mapper.h/.cpp` | MySQL errcode → `ErrorCode` |
| `redis/redis_cache.h/.cpp` | `ICache` 的 brpc Redis 实现 |
| `storage/file_system.h` | 低层文件操作接口 |
| `storage/posix_file_system.h/.cpp` | POSIX 实现 |
| `storage/local_file_storage.h/.cpp` | 原子本地对象存储 |
| `migration/migration.h` | `MigrationFile/AppliedMigration/IMigrationStore` |
| `migration/migration_scanner.h/.cpp` | 扫描、排序、SHA-256、命名校验 |
| `migration/migration_runner.h/.cpp` | up/status 编排、checksum 校验、锁释放 |
| `migration/mysql_migration_store.h/.cpp` | `schema_migrations`、GET_LOCK、迁移 SQL 执行 |

### 2.3 `backend/delivery/http/`：通用 HTTP 传输

| 文件 | 职责 |
|---|---|
| `http_request.h` | `HttpMethod`、`HttpRequestContext`、`HttpResponse`、`Handler` |
| `router.h/.cpp` | 路径/方法路由、`:param`、404/405 |
| `http_status.h/.cpp` | `ErrorCode` → HTTP 状态 |
| `json_object.h/.cpp` | 内部 JSON 构造（brpc 自带 RapidJSON） |
| `json_response.h/.cpp` | 统一 `{code,message,data,request_id}` 信封 |
| `gateway_core.h/.cpp` | request_id、路由、错误映射、访问日志（无 brpc） |
| `gateway_service.h/.cpp` | brpc `Controller` 适配器 |
| `handlers/health_handler.h/.cpp` | `/healthz`、`/readyz` |

### 2.4 `backend/app/`、`backend/tools/`、`proto/`

| 文件 | 职责 |
|---|---|
| `app/application.h/.cpp` | Composition Root、依赖生命周期、server 启停 |
| `app/server_config.h/.cpp` | `AppConfig` → `brpc::ServerOptions` |
| `app/main.cpp` | 配置加载、日志、启动/退出码 |
| `tools/migrate_main.cpp` | `imagenote_migrate up|status` |
| `proto/gateway/http_gateway.proto` | brpc HTTP master service 空消息合约 |

### 2.5 构建、测试、文档

| 文件/目录 | 职责 |
|---|---|
| `CMakeLists.txt` | 根工程、C++17、CTest |
| `cmake/Dependencies.cmake` | brpc/gflags/protobuf/leveldb/OpenSSL/ZLIB/Threads |
| `cmake/CompilerWarnings.cmake` | 项目目标 `-Wall -Wextra -Wpedantic -Werror` |
| `cmake/GoogleTest.cmake` | GTest 1.11 |
| `tests/CMakeLists.txt` | unit/integration 测试注册 |
| `tests/unit/` | shared/config/logging/executor/mysql/storage/migration/delivery/app 单元测试 |
| `tests/integration/` | MySQL、Redis 集成测试 |
| `tests/support/` | FakeClock/FakeRandom/FakeLogger/FakeFileSystem/FakeMigrationStore/TempDir/SyncWait |
| `tests/fixtures/migrations/` | 迁移 Runner 测试 SQL |
| `docs/architecture/` | 分层与生命周期 |
| `docs/api/` | 错误码/JSON 信封契约 |
| `docs/database/` | 迁移规范 |
| `docs/runbooks/` | 工具链、开发/MySQL/Redis |
| `docs/adr/` | 架构决策记录 |

---

## 3. 目标文件树（加入业务模块）

```text
backend/
├── shared/                    # 保持纯契约
├── platform/                  # 保持基础设施
├── delivery/http/             # 保持通用 HTTP
├── app/
│   ├── application.*          # Composition Root，扩展装配 Identity
│   ├── server_config.*
│   └── main.cpp
├── tools/
│   └── migrate_main.cpp
└── modules/
    ├── CMakeLists.txt
    └── identity/
        ├── CMakeLists.txt
        ├── domain/
        │   ├── user.h / user.cpp
        │   ├── user_session.h / user_session.cpp
        │   └── profile.h / profile.cpp
        ├── ports/
        │   ├── user_repository.h
        │   ├── session_repository.h
        │   ├── password_hasher.h
        │   ├── token_generator.h
        │   └── login_rate_limiter.h
        ├── application/
        │   ├── register_user.h / register_user.cpp
        │   ├── login_user.h / login_user.cpp
        │   ├── logout_user.h / logout_user.cpp
        │   ├── get_current_user.h / get_current_user.cpp
        │   ├── get_user.h / get_user.cpp
        │   └── update_profile.h / update_profile.cpp
        ├── infrastructure/
        │   ├── mysql_user_repository.h / mysql_user_repository.cpp
        │   ├── mysql_session_repository.h / mysql_session_repository.cpp
        │   ├── openssl_password_hasher.h / openssl_password_hasher.cpp
        │   ├── secure_token_generator.h / secure_token_generator.cpp
        │   └── redis_login_rate_limiter.h / redis_login_rate_limiter.cpp
        ├── delivery/http/
        │   ├── auth_middleware.h / auth_middleware.cpp
        │   ├── identity_handlers.h / identity_handlers.cpp
        │   └── identity_dto.h / identity_dto.cpp
        └── config/
            ├── identity_config.h / identity_config.cpp
            └── config/identity.conf.example
```

后续 Media/Note/Interaction 使用同样的 `domain/ports/application/infrastructure/delivery` 结构。

---

## 4. 编译边界与 CMake 文件

### 4.1 目标依赖图

```text
imagenote_shared
    ↑
    ├── imagenote_identity_domain
    │       ↑
    │   imagenote_identity_application
    │       ↑
    │   imagenote_identity_infrastructure ──> imagenote_platform
    │       ↑
    │   imagenote_identity_http ───────────> imagenote_delivery_http
    │
    └── imagenote_platform ──> bRPC/OpenSSL/...
            ↑
        imagenote_app
            ↑
        imagenote_server
```

### 4.2 文件与目标

| 文件 | 目标 | 说明 |
|---|---|---|
| `backend/CMakeLists.txt` | — | 增加 `add_subdirectory(modules)` |
| `backend/modules/CMakeLists.txt` | — | `add_subdirectory(identity)` |
| `backend/modules/identity/CMakeLists.txt` | — | 声明 Identity 子 target |
| 同上 | `imagenote_identity_domain` | 只链接 `imagenote_shared` |
| 同上 | `imagenote_identity_application` | 链接 domain + shared |
| 同上 | `imagenote_identity_infrastructure` | 链接 application + platform |
| 同上 | `imagenote_identity_http` | 链接 application + delivery |
| `backend/modules/identity/config/identity_config.*` | `imagenote_identity_config` | 链接 shared + platform parser；只由 app 链接，不进入 delivery |
| `backend/app/CMakeLists.txt` | `imagenote_app` / `imagenote_server` | 链接 Identity infra/http |
| `tests/CMakeLists.txt` | identity tests | unit/integration labels |

约束：

- `imagenote_identity_domain` **禁止**链接 platform、delivery、brpc。
- `imagenote_identity_application` **禁止**链接 platform、delivery。
- `imagenote_identity_infrastructure` 不暴露到 Delivery。
- `imagenote_identity_http` 不直接 include MySQL/Redis 实现。
- 只有 `imagenote_app` 同时看到所有模块的 infrastructure 和 http。

---

## 5. Phase 2 文件变更表

### 5.1 新增文件

| 文件 | 职责 | 依赖 | 对应测试 |
|---|---|---|---|
| `migrations/0002_identity_users.up.sql` | `users` 表 | — | 迁移集成测试 |
| `migrations/0003_identity_sessions.up.sql` | `user_sessions` 表 | 0002 | 迁移集成测试 |
| `backend/modules/CMakeLists.txt` | 模块聚合 | — | 构建 |
| `backend/modules/identity/CMakeLists.txt` | Identity targets | — | 构建 |
| `backend/modules/identity/domain/user.h/.cpp` | User 实体、用户名/状态规则 | shared | domain 单元测试 |
| `backend/modules/identity/domain/user_session.h/.cpp` | Session、过期/撤销 | shared | domain 单元测试 |
| `backend/modules/identity/domain/profile.h/.cpp` | display_name/bio 校验 | shared | domain 单元测试 |
| `backend/modules/identity/ports/user_repository.h` | User 仓储接口 | domain/shared | fake + unit |
| `backend/modules/identity/ports/session_repository.h` | Session 仓储接口 | domain/shared | fake + unit |
| `backend/modules/identity/ports/password_hasher.h` | 密码哈希接口 | shared | fake + unit |
| `backend/modules/identity/ports/token_generator.h` | Token 生成接口 | shared | fake + unit |
| `backend/modules/identity/ports/login_rate_limiter.h` | 登录限频接口（Phase 7，暂不实现） | shared | 延后 |
| `backend/modules/identity/application/register_user.h/.cpp` | 注册用例 | domain/ports | application 单元 |
| `backend/modules/identity/application/login_user.h/.cpp` | 登录用例 | domain/ports | application 单元 |
| `backend/modules/identity/application/logout_user.h/.cpp` | 登出用例 | domain/ports | application 单元 |
| `backend/modules/identity/application/get_current_user.h/.cpp` | 当前用户 | domain/ports | application 单元 |
| `backend/modules/identity/application/get_user.h/.cpp` | 公开资料 | domain/ports | application 单元 |
| `backend/modules/identity/application/update_profile.h/.cpp` | 更新资料 | domain/ports | application 单元 |
| `backend/modules/identity/infrastructure/mysql_user_repository.h/.cpp` | MySQL User 仓储 | application/platform | MySQL 集成 |
| `backend/modules/identity/infrastructure/mysql_session_repository.h/.cpp` | MySQL Session 仓储 | application/platform | MySQL 集成 |
| `backend/modules/identity/infrastructure/openssl_password_hasher.h/.cpp` | 密码哈希实现 | ports/platform executor | hasher 单元/集成 |
| `backend/modules/identity/infrastructure/secure_token_generator.h/.cpp` | Token + hash | ports/platform crypto | token 单元 |
| `backend/modules/identity/infrastructure/redis_login_rate_limiter.h/.cpp` | 登录限频（Phase 7，暂不实现） | ports/platform redis | 延后 |
| `backend/modules/identity/application/authenticate_session.h/.cpp` | Bearer token → user/session 上下文 | domain/ports | application 单元 |
| `backend/modules/identity/delivery/http/auth_middleware.h/.cpp` | Bearer 校验、请求上下文填充 | application/delivery | API 集成 |
| `backend/modules/identity/delivery/http/identity_handlers.h/.cpp` | 6 个 Identity API | application/delivery | API 集成 |
| `backend/modules/identity/delivery/http/identity_dto.h/.cpp` | 请求/响应 DTO 与校验 | application | API 集成 |
| `backend/delivery/http/json_reader.h/.cpp` | JSON 请求解析抽象 | delivery | delivery 单元 |
| `backend/modules/identity/config/identity_config.h/.cpp` | auth/session/hash 配置 | platform config | config 单元 |
| `config/identity.conf.example` | 业务配置示例 | — | 文档 |
| `tests/support/fake_user_repository.h` | User 仓储 fake | ports | unit |
| `tests/support/fake_session_repository.h` | Session 仓储 fake | ports | unit |
| `tests/support/fake_password_hasher.h` | 哈希 fake | ports | unit |
| `tests/support/fake_token_generator.h` | Token fake | ports | unit |
| `tests/support/fake_login_rate_limiter.h` | 限频 fake（Phase 7） | ports | 延后 |
| `tests/unit/identity/...` | Domain/Application 测试 | — | unit |
| `tests/integration/mysql/identity_repository_integration_test.cpp` | 仓储集成 | MySQL | mysql |
| `tests/integration/http/identity_api_integration_test.cpp` | API 全链路 | MySQL | integration |
| `docs/api/identity.md` | Identity API 契约 | — | 文档 |
| `docs/database/identity-schema.md` | users/sessions schema | — | 文档 |
| `docs/adr/0002-identity-authentication.md` | 密码/Token/Session 决策 | — | 文档 |

### 5.2 修改文件

| 文件 | 修改内容 | 原因 |
|---|---|---|
| `backend/CMakeLists.txt` | `add_subdirectory(modules)` | 接入 Identity |
| `backend/app/application.h/.cpp` | 装配 Identity repositories/use cases/middleware/routes | Composition Root |
| `backend/app/CMakeLists.txt` | 链接 Identity domain/application/infrastructure/http targets | 构建 |
| `backend/app/main.cpp` | 加载 `config/identity.conf` | 业务配置 |
| `backend/shared/request_context.h` | 增加 `session_id` | 认证上下文 |
| `backend/delivery/http/http_request.h` | 增加 `body`、`session_id` | 请求传输 |
| `backend/delivery/http/gateway_service.cpp` | 复制 request attachment、补 PATCH 映射、提取纯 IP | 请求传输 |
| `backend/delivery/http/json_reader.h/.cpp` | 新增 JSON 请求解析 | 请求传输 |
| `backend/delivery/http/router.h/.cpp` | 增加 `RouteOptions.requires_auth` | Auth |
| `backend/delivery/http/gateway_core.h/.cpp` | 执行认证钩子；错误短路 | Auth |
| `backend/delivery/http/CMakeLists.txt` | 加入 `json_reader.cpp` | 构建 |
| `migrations/README.md` | 补充 Identity migrations 说明 | 文档 |
| `backend/platform/config/config_loader.*` | 通用 key=value 解析能力，供业务配置复用 | 配置边界 |
| `config/imagenote.conf.example` | 平台配置保持；不掺业务字段 | 分离 |
| `tests/CMakeLists.txt` | 注册 Identity 测试、标签 | 测试 |
| `docs/architecture/phase1-layering.md` | 补充业务模块与边界 | 文档 |
| `AGENTS.md` | 增加 Identity 测试/运行命令 | 开发 |

---

## 6. 依赖矩阵

| 模块 | shared | platform | delivery | identity domain | identity app | identity infra | identity http |
|---|---|---|---|---|---|---|---|
| shared | — | 禁止 | 禁止 | — | — | — | — |
| platform | 允许 | — | 禁止 | 禁止 | 禁止 | — | — |
| delivery | 允许 | 禁止 | — | 禁止 | 禁止 | 禁止 | — |
| identity domain | 允许 | 禁止 | 禁止 | — | — | — | — |
| identity app | 允许 | 禁止 | 禁止 | 允许 | — | — | — |
| identity infra | 允许 | 允许 | 禁止 | 允许 | 允许 | — | — |
| identity http | 允许 | 禁止 | 允许 | 允许 | 允许 | 禁止 | — |
| app | 允许 | 允许 | 允许 | 允许 | 允许 | 允许 | 允许 |

`imagenote_identity_config` 由 `app` 加载后以值传入 Identity；`identity_http`
不链接它，也不链接 `platform/config`。

---

## 7. 文件级实现顺序

1. **配置/迁移**
   - `platform/config` 通用 key=value 解析（如需要）
   - `migrations/0002_identity_users.up.sql`
   - `migrations/0003_identity_sessions.up.sql`
   - `identity/config/identity_config.*`
2. **Domain**
   - `domain/user.*`
   - `domain/user_session.*`
   - `domain/profile.*`
3. **Ports + Fakes**
   - `ports/user_repository.h`
   - `ports/session_repository.h`
   - `ports/password_hasher.h`
   - `ports/token_generator.h`
   - `ports/login_rate_limiter.h`
   - tests/support fake 实现
4. **Crypto/Token**
   - `infrastructure/openssl_password_hasher.*`
   - `infrastructure/secure_token_generator.*`
   - 确认密码哈希的执行器/异步方案
5. **MySQL Repository**
   - `infrastructure/mysql_user_repository.*`
   - `infrastructure/mysql_session_repository.*`
6. **Application Use Cases**
   - `register_user.*`
   - `login_user.*`
   - `logout_user.*`
   - `get_current_user.*`
   - `get_user.*`
   - `update_profile.*`
7. **HTTP Middleware / DTO / Handlers**
   - `delivery/http/auth_middleware.*`
   - `delivery/http/identity_dto.*`
   - `delivery/http/identity_handlers.*`
   - `delivery/http/router|gateway_core` 中间件接入
8. **Composition Root**
   - `app/application.*` 装配
   - `app/main.cpp` 配置加载
9. **Tests/Docs**
   - unit/integration/API 测试
   - API/schema/ADR 文档
10. **验收**
   - clean build、unit、MySQL 集成、API smoke、安全/并发测试。

---

## 8. 文件级验收标准

- `backend/CMakeLists.txt` 构建所有 Identity targets；没有循环依赖。
- Identity domain/application 的 include 中不出现 platform、brpc、mysql、redis、delivery。
- Identity infrastructure 才 include `platform/mysql`、`platform/crypto`、`platform/executor`。
- Identity http 不 include `platform/mysql`/`platform/redis`。
- `users`/`user_sessions` 迁移可应用、可重复执行、checksum 稳定。
- 6 个 Identity API 通过统一 envelope、request_id、401/409；Phase 7 已加入 429
  登录限频，见 ADR 0007。
- 密码/Token 不出现在日志；错误响应不泄漏内部细节。
- 并发重复注册、过期/撤销 Token 有测试。
- 密码哈希不在 bthread 上阻塞。
- Phase 1 health/readyz/404/405/迁移不回归。

---

## 9. 原开放决策（已于 2026-12-07 收敛）

以下决策已写入 `docs/adr/0002-identity-authentication.md`，后续实现不得再自行改变：

1. 登录标识：Phase 2 仅 username；输入规范化为小写 `[a-z0-9_]{3,32}`。
2. 密码哈希：OpenSSL PBKDF2-HMAC-SHA256，120,000 次迭代，自描述哈希串。
3. 哈希执行：独立有界 CPU executor + bthread 友好等待；队列满返回 503。
4. Token：Bearer + 32 字节随机 token，数据库只存 SHA-256 hex。
5. Session：固定 7 天，多 Session，logout 撤销，惰性过期。
6. 登录限频：Phase 2 未实现；Phase 7 已通过原子缓存计数与 ADR 0007 落地。
7. 配置：独立 `config/identity.conf`；不在 `AppConfig` 中掺业务字段。
8. 迁移编号：`0002 users` + `0003 sessions`。
9. `http_demo`/`docs/superpowers`：保留，不删除。

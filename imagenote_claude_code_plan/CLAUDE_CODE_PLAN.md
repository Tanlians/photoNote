# ImageNote 图片笔记社区：Claude Code 开发计划

> Claude Code 开始任务前必须先阅读本文件和仓库根目录的 `CLAUDE.md`。本项目按阶段、按模块渐进开发；每阶段都必须保持可编译、可测试。不要一次性生成整个系统。

## 1. 项目目标与已确定约束

实现一个类似小红书的图片笔记社区：用户注册/登录、发布图文笔记、浏览信息流、查看详情、评论、点赞、个人主页；后续可增加关注、收藏、搜索、审核和推荐。

- 前端：Vue 3 + TypeScript + Vite。
- 后端：C++17 + Apache bRPC + Protobuf。
- 构建：CMake。
- 数据库：MySQL / InnoDB。
- 缓存：Redis。
- 入口：Nginx。
- 图片：第一阶段本地文件系统；通过存储接口预留 S3 兼容对象存储。
- 部署：第一阶段单台 Ubuntu/Debian 服务器。
- 服务器目标：16 CPU cores、32GB RAM、1TB NVMe、1Gbps。
- 规模目标：10,000 注册用户、约 1,000 同时活跃用户。
- 性能目标：100 QPS 正常负载、300 QPS API 峰值、500 QPS 短时突发压测；这是待验证目标，不是性能承诺。
- C++ 测试：GoogleTest；前端测试：Vitest；压测：k6/wrk；数据库基准：sysbench。

### 当前已有工程的已知情况

仓库可能包含之前生成的 `imagenote_brpc` starter：bRPC HTTP Gateway、RapidJSON JSON 解析、Multipart 上传解析、MySQL 连接池雏形、注册/登录、笔记发布/列表、图片上传、SQL 初始化脚本和 Nginx 示例。

已知缺口必须核查，不能假设已完成：
- `business.proto` 中的业务 Protobuf Service 合约尚未全部实现/注册。
- 业务逻辑有一部分集中在 HTTP Gateway，需要迁移到业务模块。
- 连接池曾使用 `std::condition_variable`；bthread 路径上阻塞等待可能阻塞 worker，必须评估并替换为 bthread 友好等待或独立 DB executor。
- SQL 层曾使用字符串转义，必须改成 Prepared Statements。
- 图片存储初版是本地目录，需补充安全 key、原子写入、失败清理和元数据一致性处理。
- 第一版工程不代表生产就绪。先审计、编译、测试，再决定改造。

## 2. 最重要的架构原则：三种边界不能混淆

### 2.1 业务模块（Business / Domain）——系统做什么

- Identity：用户注册、登录、登出、Session、用户资料。
- Note：发布、编辑、删除、详情、列表、笔记图片关联。
- Interaction：评论、点赞、取消点赞、收藏（后续）。
- Media：图片上传、图片元数据、缩略图状态、删除。
- Feed：最新流先做简单查询；关注流/推荐流后续独立演进。
- Moderation：举报、审核、屏蔽（后续）。

业务模块定义业务实体、业务规则和用例，不直接依赖 bRPC Controller、MySQL C API、Redis 客户端、Nginx 路径或本地文件路径。

### 2.2 应用/传输架构（Application / Delivery）——请求如何进入和编排

- HTTP Gateway：解析 HTTP、JSON、Multipart、认证头；把输入转换成 Command/Query；调用 Application Use Case；编码响应。
- Protobuf RPC：定义内部 RPC 合约；只有确有进程边界/调用需求时才使用，不为每个模块强行拆服务。
- Application Use Cases：`RegisterUser`、`LoginUser`、`PublishNote`、`ListNotes`、`AddComment`、`LikeNote`、`UploadImage` 等。
- Composition Root：创建依赖、装配 Repository、Cache、Storage 和模块服务。

HTTP Handler 不写业务规则、不写 SQL。业务规则不依赖 HTTP 状态码。

### 2.3 底层技术/存储（Infrastructure）——数据和文件如何保存

- MySQL：权威业务数据、关系、事务、唯一约束。
- Redis：可重建缓存、限流/短期辅助状态、热点计数；不是唯一权威数据源。
- LocalFileStorage：第一阶段图片二进制文件存储。
- S3ObjectStorage：后续对象存储适配器。
- MySQL Repository：Prepared Statements、事务和 SQL 实现。
- Redis Cache：统一 key schema、TTL、失效策略。

依赖方向：`Delivery -> Application -> Domain`；`Infrastructure` 实现 Application/Domain 定义的 ports。Domain 不依赖 HTTP、bRPC、MySQL、Redis、RapidJSON 或文件系统实现。

## 3. 目标部署/运行架构：模块化单体（Modular Monolith）

```text
Vue 3 SPA
   |
   v
Nginx (TLS / rate limit / reverse proxy / static assets)
   |-----------------------> /uploads/* -> Nginx 直接读取图片
   v
bRPC HTTP Gateway (协议适配，不放业务规则)
   |
   +--> Identity module
   +--> Note module
   +--> Interaction module
   +--> Media module
            |
            +--> Repository ports --> MySQL adapters --> MySQL
            +--> Cache ports ------> Redis adapter ----> Redis
            +--> Storage port -----> Local/S3 adapter -> File/Object storage
```

第一阶段：一个 bRPC Server 进程、一个部署单元，内部按业务模块隔离。模块之间通过公开 Application Facade / 明确接口交互，不访问对方内部 DAO。不要现在拆微服务、引入 Kubernetes、分库分表或复杂消息队列。未来只有在独立扩缩容、团队所有权或故障隔离有真实需求时才拆服务。

## 4. 推荐仓库目录结构

按现有仓库渐进迁移，不要为了目录美观一次性大重写。

```text
imagenote/
├── CLAUDE.md
├── CLAUDE_CODE_PLAN.md
├── CMakeLists.txt
├── cmake/
├── proto/{common,gateway,internal}/
├── backend/
│   ├── app/{main.cpp,composition_root.cpp,server_config.cpp}
│   ├── delivery/{http/{gateway,handlers,json,multipart},rpc}/
│   ├── modules/
│   │   ├── identity/{domain,application,ports,infrastructure}/
│   │   ├── note/{domain,application,ports,infrastructure}/
│   │   ├── interaction/{domain,application,ports,infrastructure}/
│   │   └── media/{domain,application,ports,infrastructure}/
│   ├── platform/{mysql,redis,storage,crypto,config,logging,observability}/
│   └── shared/{result,error,pagination,types}/
├── frontend/src/{api,components,features,router,stores,pages}/
├── migrations/
├── deploy/{nginx,systemd,config}/
├── tests/{unit,integration,api,load}/
└── docs/{architecture,api,database,adr,runbooks}/
```

## 5. 业务模块职责和核心模型

### Identity
功能：注册、登录、登出、当前用户、资料修改、Session/token 校验和撤销。
模型：`User`、`UserSession`、`UserProfile`。
规则：密码只保存安全哈希；Token 使用高熵随机值，数据库只保存 token hash；登录限频；鉴权/授权在 Application 层统一处理。

### Media
功能：图片上传、元数据查询、访问 URL、未引用图片清理、缩略图（后续）。
模型：`MediaObject`、`MediaVariant`、`MediaStatus`。
规则：服务端生成随机对象 key；校验大小、扩展名、MIME、magic bytes；防路径穿越；临时文件写完后原子 rename；数据库事务无法回滚文件系统，需补偿/清理流程；单文件先限制 10MB；上传并发单独限制；图片 GET 由 Nginx 提供，不经 bRPC。

### Note
功能：发布、编辑、删除、详情、最新列表、用户笔记列表、多图片关联。
模型：`Note`、`NoteMedia`、`NoteVisibility`（按需）。
规则：只有作者/授权角色可修改；先上传图片取得 Media ID，再创建笔记关联；使用稳定游标分页，不用大 OFFSET；定义删除笔记后媒体保留/清理策略。

### Interaction
功能：评论、删除自己的评论、点赞/取消点赞；收藏后续。
模型：`Comment`、`NoteLike`、`NoteFavorite`。
规则：`(user_id,note_id)` 唯一约束防重复点赞；点赞接口幂等；最终关系数据落 MySQL；Redis 计数是缓存，需有回源/修复策略。

### Feed（后续）
第一阶段只实现最新笔记列表；关注流/热门流/推荐排序后续演进。Feed 是查询/聚合能力，不要把推荐算法塞进 Note Domain。

## 6. 技术栈和职责对照

| 层 | 技术 | 负责 | 不负责 |
|---|---|---|---|
| UI | Vue 3 + TypeScript + Vite | 页面、组件、交互 | 数据持久化 |
| 路由/状态 | Vue Router + Pinia | 页面路由、跨页面 UI 状态 | 后端授权/权威 Session |
| API | bRPC HTTP Service + Protobuf | 接入、服务契约 | 核心业务规则 |
| JSON | RapidJSON（或已有库） | JSON 编解码 | Domain 模型 |
| 关系数据 | MySQL/InnoDB | 权威数据、事务、约束 | 图片二进制 |
| 缓存 | Redis | 热点缓存、限流辅助、计数 | 权威业务关系 |
| 图片 | Local FS（先）/ S3（后） | 原图和衍生图文件 | 图片业务元数据关系 |
| 入口 | Nginx | TLS、限流、反向代理、静态图片 | 业务处理 |
| 构建/测试 | CMake、GoogleTest、Vitest、k6、wrk | 构建、验证、压测 | 生产监控替代品 |

### 数据存储边界

**MySQL 存：** users、password hash、session token hash、note 文本/作者/状态/时间、media 元数据和 object key、comments、likes、favorites。

**MySQL 不存：** 图片二进制、大量可重建缓存。

**Redis 存：** 用户/笔记热点缓存、可选 session 辅助数据、限流计数、热点计数。统一 key 前缀、TTL 和失效策略；第一阶段采用 Cache-Aside，不做复杂双写一致性。

**文件系统存：** 图片原图/缩略图。数据库存 object key 或相对 key，不将机器绝对路径作为业务 ID。业务只依赖 `IObjectStorage`/`IFileStorage` 接口。

## 7. 第一版 API 范围

统一前缀 `/api/v1`。请求/响应契约写入 `docs/api/`，前后端保持一致。

Identity：
- `POST /user/register`
- `POST /user/login`
- `POST /user/logout`
- `GET /user/me`
- `GET /users/{user_id}`
- `PATCH /user/profile`

Media：
- `POST /images/upload`
- `GET /images/{media_id}`（元数据/访问 URL，不通过 bRPC 传图片文件）
- `DELETE /images/{media_id}`（权限及引用检查）

Note：
- `POST /notes`
- `GET /notes`
- `GET /notes/{note_id}`
- `PATCH /notes/{note_id}`
- `DELETE /notes/{note_id}`
- `GET /users/{user_id}/notes`

Interaction：
- `GET /notes/{note_id}/comments`
- `POST /notes/{note_id}/comments`
- `DELETE /comments/{comment_id}`
- `PUT /notes/{note_id}/like`
- `DELETE /notes/{note_id}/like`

响应统一包含业务错误码、message、data、request_id；不得把 SQL 错误或内部堆栈返回客户端。

## 8. 数据库表和索引

第一阶段表：`users`、`user_sessions`、`media_objects`、`notes`、`note_media`、`comments`、`note_likes`。

建议约束/索引：
- `users.username` 或手机号唯一。
- `user_sessions.token_hash` 唯一。
- `notes(user_id, created_at, id)`。
- `notes(status, created_at, id)`。
- `note_media(note_id, sort_order)`。
- `comments(note_id, created_at, id)`。
- `note_likes(user_id, note_id)` 唯一。
- 列表查询采用与排序条件一致的游标分页。
- InnoDB、utf8mb4；时间以 UTC 存储，展示层转换时区。
- 通过版本化 migration 管理 schema，不依赖人工改表。

## 9. 模块依赖规则（必须遵守）

1. Domain 不 include bRPC、MySQL、Redis、RapidJSON、Nginx 或文件系统实现头文件。
2. Application 依赖 Domain 和接口，不依赖具体 MySQL/Redis 实现。
3. Infrastructure 实现 Repository、Cache、Storage 等接口。
4. Delivery 只做协议转换、参数校验、认证上下文提取、调用 Use Case 和响应编码。
5. 模块不能直接访问其他模块的内部 Repository/DAO。
6. 跨模块调用走公开 Application Facade / Query interface。
7. 不创建无意义的 `common` 大杂烩；共享代码必须稳定且确实跨模块。
8. Domain 不使用 SQL row/ORM model 作为业务实体。
9. 所有外部输入校验；所有 SQL 使用 Prepared Statements。
10. 所有线程池、连接池、队列、上传任务都有上限、超时、错误处理和监控。

## 10. 分阶段开发路线与验收

### Phase 0 — 仓库审计和工程基线（Claude Code 第一任务）
- 检查目录、CMake、proto、依赖版本、现有功能、git status。
- Ubuntu/Debian clean build，记录 bRPC/Protobuf/OpenSSL/MySQL client/Redis client 版本。
- 建立 clang-format、编译警告、CTest、GoogleTest、AGENTS/ADR。
- 输出差距清单和最小重构步骤。
- 验收：clean build + CTest 成功；不覆盖用户改动；不做无关重构。

### Phase 1 — 分层骨架和基础设施
- Composition Root；统一 Result/Error、配置、日志、request_id。
- MySQL Prepared Statement wrapper、连接池接口。
- Redis client/cache adapter。
- `IObjectStorage` + `LocalFileStorage`。
- migration 工具和基础测试。
- 验收：Domain/Application 可脱离具体 DB/Redis/FS 测试；fake adapter 可替换基础设施。

### Phase 2 — Identity
- 注册、登录、登出、当前用户、资料；安全密码哈希、随机 Token、Token hash 存储。
- 验收：重复账号、错误密码、过期/撤销 Token 正确；明文密码和 Token 不入日志；并发注册唯一约束有效。

### Phase 3 — Media
- 上传、校验、元数据、访问 URL、删除策略；LocalFileStorage；安全 key、原子落盘、大小和并发限制。
- 验收：伪造图片、路径穿越被拒绝；失败不遗留不可追踪文件；Nginx 可直接访问图片。

### Phase 4 — Note
- 发布、编辑、删除、详情、列表、用户笔记、多图片关联；游标分页和索引。
- 验收：权限正确、图片关联完整、分页稳定、事务边界明确。

### Phase 5 — Interaction
- 评论、删除评论、点赞/取消点赞、幂等和唯一约束。
- 验收：并发重复点赞不产生重复关系；用户不能删除他人评论；计数可核对/修复。

### Phase 6 — Vue 前端
- Vue 3 + TS + Vite；Vue Router、Pinia；登录注册、首页、笔记详情、发布、个人主页、评论点赞。
- API client、统一错误、上传进度、loading/empty/error 状态。
- 验收：Vitest/E2E 基础测试；Token 存储策略明确，优先评估 HttpOnly Cookie，Bearer token 必须评估 XSS 风险。

### Phase 7 — 性能、安全和稳定性
- k6/wrk API；sysbench MySQL；图片 GET/上传独立压测。
- 监控 bRPC、DB pool、Redis、Nginx、磁盘和网络。
- 验收：100 QPS 稳定；300 QPS 按 SLA 验证；500 QPS 短时过载能限流并恢复；2–4 小时 soak 无持续内存增长/连接泄漏/队列堆积；DB 和图片异机备份且恢复演练通过。

## 11. 单机资源初始基线（必须以压测调整）

16 cores / 32 GB RAM / 1 TB NVMe / 1 Gbps：
- MySQL InnoDB buffer pool：8 GB 起步。
- Redis maxmemory：2 GB 起步。
- bRPC 应用 RSS 预算：观察并先控制在约 4–6 GB。
- Nginx 通常数百 MB 以内。
- 其余留给 Linux page cache、文件缓存和安全余量。
- bRPC MySQL pool：32 起步，压测 16/32/48/64。
- MySQL max_connections：约 150 起步，不代表应用开 150 条连接。
- 图片单文件 10MB 起步；上传并发单独限制；图片 GET 走 Nginx。

性能目标：读 API P95 <= 200ms、P99 <= 500ms；非限流错误率 < 0.1%；正常峰值 CPU 尽量 < 70%；不允许 OOM、持续 swap thrashing、DB pool 长时间等待或无限队列增长。单机是单点故障，数据库和图片必须异机备份并演练恢复。

## 12. 推荐参考项目和资料

### bRPC / C++ 后端
- Apache bRPC：<https://github.com/apache/brpc>
- bRPC HTTP Service：<https://github.com/apache/brpc/blob/master/docs/en/http_service.md>
- bRPC Server：<https://github.com/apache/brpc/blob/master/docs/en/server.md>
- bRPC 示例：重点看 `example/http_c++/`、server、bthread、IOBuf、benchmark。
- C++ Clean Architecture template：<https://github.com/jbraaksma/cpp-clean-architecture-template>
- GoogleTest：<https://github.com/google/googletest>
- 参考重点：分层边界、CMake target、服务注册、Controller/attachment、单测和集成测试。不要把单个 example 当完整业务架构。

### 前端
- Vue 3：<https://vuejs.org/>
- create-vue：<https://github.com/vuejs/create-vue>
- Vue Router：<https://router.vuejs.org/>
- Pinia：<https://pinia.vuejs.org/>

### 数据和存储
- MySQL 8.4 Manual：<https://dev.mysql.com/doc/refman/8.4/en/>
- Redis Docs：<https://redis.io/docs/latest/>
- MinIO：<https://github.com/minio/minio>、<https://docs.min.io/>
- 重要提醒：MinIO 上游 GitHub 仓库在 2026-04-25 被归档；评估当前维护、发行方式和 AGPLv3 许可证义务后再采用。业务层只依赖 S3/对象存储接口，不绑定具体厂商 SDK。
- Modular Monolith 结构思想参考（.NET 示例，只借鉴边界，不照搬技术）：<https://github.com/ali-golshani/CleanArchitecture>

## 13. Claude Code 执行纪律

1. Claude Code 会自动读取仓库根目录 `CLAUDE.md`；每次任务仍须阅读本计划和相关模块文档。
2. 涉及多文件或跨模块改动时，先给出实施计划和验收标准；任务较大时先拆分为可独立验证的小步骤。
3. 先检查 `git status`、当前代码和现有测试，不覆盖用户改动。
4. 一次只做一个可验收任务/一个阶段。
5. 修改前先说明范围、文件清单和设计理由。
6. 适用时先写/更新测试，再实现。
7. 完成后执行格式化、编译、相关单测/集成测试。
8. 汇报修改文件、实现内容、实际执行的测试结果、未完成项和风险。
9. 不得声称未执行的构建/测试已通过。
10. 未经批准不引入大型依赖、微服务、消息队列、Kubernetes 或分布式数据库。
11. 不为追求“架构整洁”一次性重写所有代码；渐进迁移并保持可编译。

**Claude Code 的首个任务：只执行 Phase 0 仓库审计，不要直接开始开发业务功能。** 输出当前结构、模块边界评估、已有功能、依赖版本、构建问题、差距清单和最小变更计划。

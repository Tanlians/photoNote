# ImageNote / photoNote

ImageNote 是一个图片笔记社区：用户上传图片、发布图文笔记、浏览他人笔记，并进行评论和点赞。

后端是 **C++17 + Apache bRPC** 的模块化单体，前端是 **Vue 3 + TypeScript + Vite**。项目采用分层架构，业务模块之间只通过应用查询端口交互，不拆微服务。

当前阶段：

- Phase 1：bRPC/HTTP/MySQL/Redis/迁移/日志基础设施
- Phase 2：Identity 注册、登录、Session、资料
- Phase 3：Media 图片上传、校验、本地对象存储
- Phase 4：Note 笔记 CRUD、游标分页、图片关联
- Phase 5：Interaction 评论、点赞、互动统计
- Phase 6：Vue 前端
- Phase 7：登录限频、维护清理、N+1 优化、媒体 key/校验和完整性、压测/健康快照/备份恢复工具
- Phase 8：浏览计数、点赞/浏览排行榜、完整榜单页、图片灯箱浏览与下载

> 本 README 同时作为编译、运行和运维入口。更细的 API、数据库和设计文档在
> [`docs/`](docs/) 下。

---

## 1. 快速开始

当前本机 checkout 路径：

```text
/home/land/lllttt/bbrpc
```

下面命令都假设当前目录是仓库根目录。全新环境先完成第 5 节的编译环境准备。

```bash
cd /home/land/lllttt/bbrpc
source ./env.sh

# 一键启动 MySQL、Redis、后端和 Vite
./scripts/start_all.sh
```

浏览器访问：

```text
本机：    http://127.0.0.1:5173
局域网：  http://<本机局域网IP>:5173
后端 API：http://127.0.0.1:8080/api/v1
```

停止：

```bash
./scripts/stop_all.sh
# 如果 MySQL/Redis 还要给其他项目使用：
./scripts/stop_all.sh --keep-deps
```

`start_all.sh` 会按需编译后端、安装前端依赖，并跳过已经运行的服务。首次使用新数据库时，还需要先执行数据库迁移（见第 8.2 节）。

默认启动的是 Vite 开发链路：

```text
浏览器 :5173
  ├── /        → Vite 开发服务器
  ├── /api/    → Vite 代理 → bRPC :8080
  └── /uploads → Vite 开发中间件 → var/uploads
```

也可以同时启动项目内用户态 Nginx：

```bash
./scripts/start_all.sh --with-nginx
```

如果希望 **只暴露 Nginx，不启动 Vite**：

```bash
./scripts/start_all.sh --nginx-only
```

`--with-nginx` 是“Vite + Nginx 同时运行”，所以 `5173` 和 `8088` 都可访问；
`--nginx-only` 不启动 Vite，但仍会构建 `frontend/dist`，只通过 `8088` 提供页面。

Nginx 监听 `8088`，实际链路：

```text
浏览器 :8088 → Nginx
  ├── /        → frontend/dist
  ├── /api/    → 127.0.0.1:8080 bRPC
  ├── /healthz → bRPC
  ├── /readyz  → bRPC
  └── /uploads → var/uploads
```

当前系统没有通过 sudo 安装 Nginx；`start_nginx.sh` 会按需把 Ubuntu 的
`nginx-core`/`nginx-common` 包解压到 `.deps/nginx-root`，无需 root。Nginx 配置生成在
`var/nginx/nginx.conf`，日志在 `var/log/imagenote/nginx-*.log`。

Vite 仍可用于热更新（`:5173`），Nginx（`:8088`）用于验证生产式的静态文件、API 反代、
uploads 和限流。前端会把 `/uploads/*` 图片 URL 归一化为当前页面同源路径，因此
`:5173` 和 `:8088` 两个入口都能正常显示图片。生产 TLS 示例仍在 `deploy/nginx/`，
不会被 `start_all.sh` 自动部署。

`server.trusted_proxy_ip=127.0.0.1` 让后端只信任本机 Nginx 发来的 `X-Real-IP`，
因此 Nginx 模式下访问日志和登录限频仍使用真实客户端 IP。

---

## 2. 技术栈

| 层 | 技术 |
|---|---|
| 后端语言 | C++17 |
| 后端框架 | Apache bRPC 1.18.0 HTTP / Protobuf |
| 构建 | CMake 3.16+（本机 3.22.1）、Ninja |
| 数据库 | MySQL 8.0.46（本地用户态实例，端口 3307） |
| 缓存 | Redis 8.x（127.0.0.1:6379） |
| 对象存储 | 本地文件系统 `LocalFileStorage`；开发由 Vite `/uploads` 提供，生产由 Nginx 提供 |
| 测试 | GoogleTest 1.11、CTest、HTTP smoke 脚本 |
| 前端 | Vue 3.5、TypeScript 5.7、Vite 6、Vue Router 4、Pinia 2 |
| 前端视觉 | Pixelium Design 风格的像素主题 + Fusion Pixel 字体（SIL OFL 1.1） |
| 前端测试 | Vitest 3 |
| 压测/运维 | Python 3 标准库 HTTP 压测器、mysqlslap、bash 运维脚本 |

---

## 3. 目录结构

```text
photoNote/
├── backend/                    # C++ 后端
│   ├── shared/                 # 纯契约：Result/Error、端口、日志接口、ObjectKey
│   ├── platform/               # 基础设施实现：配置、日志、MySQL、Redis、存储、迁移
│   ├── delivery/http/          # 通用 HTTP：Router、GatewayCore、JSON、Multipart
│   ├── modules/                # 业务模块
│   │   ├── identity/           # 用户、Session、登录限频
│   │   ├── media/              # 图片上传、元数据、孤儿图片清理
│   │   ├── note/               # 笔记 CRUD、分页、note_media
│   │   └── interaction/        # 评论、点赞、互动汇总
│   ├── app/                    # Composition Root、main、MaintenanceService
│   └── tools/                  # imagenote_migrate 迁移 CLI
├── frontend/                   # Vue 3 前端
│   ├── src/api/                # API client、类型、token
│   ├── src/components/         # 公共组件
│   ├── src/views/              # 页面
│   ├── src/stores/             # Pinia stores
│   ├── src/router/             # 路由和守卫
│   └── tests/                  # Vitest
├── proto/gateway/              # bRPC HTTP master service proto
├── migrations/                 # 版本化 MySQL 迁移
├── tests/                      # unit / integration / support / fixtures
├── config/                     # 配置示例；本地实际配置被 gitignore
├── scripts/                    # 编译、测试、启动、压测、备份等脚本
├── deploy/
│   ├── nginx/                  # Nginx 示例和说明
│   └── monitoring/             # Prometheus/Blackbox/告警示例
├── docs/                       # ADR、API、数据库、架构、runbook
├── cmake/                      # 依赖查找、警告、GoogleTest 模块
├── http_demo/                  # 独立 bRPC HTTP demo，不参与根构建
├── CMakeLists.txt
├── env.sh
├── AGENTS.md
└── README.md
```

以下目录**不提交 Git**：

```text
brpc-1.18.0/        # bRPC 源码和构建产物
.deps/              # 用户态依赖、MySQL 二进制/数据、本地密码
build/              # CMake 构建目录
frontend/node_modules/
frontend/dist/
var/                # 运行日志、PID、上传文件、备份
rpc_data/           # bRPC rpcz/profiling 生成数据
```

---

## 4. 架构和模块定义

### 4.1 分层依赖

```text
Domain
  ↑
Ports            (接口)
  ↑
Application      (用例/业务规则)
  ↑
Delivery HTTP    (只做协议解析/响应)
  ↑
app              (Composition Root)

Infrastructure  实现 Ports，接触 MySQL/Redis/文件系统
Platform        基础设施适配器
```

约束：

- Domain 不依赖 bRPC、HTTP、MySQL、Redis、RapidJSON、文件系统实现。
- Application 只依赖 Domain + Ports。
- HTTP Handler 只解析/校验传输数据、建立上下文、调用用例、序列化响应。
- MySQL、Redis、对象存储都是可替换 Port/Adapter。
- MySQL 是事实来源；Redis 是可重建缓存/限频辅助存储。
- 图片二进制走文件系统（开发由 Vite、生产由 Nginx 静态服务），不经 bRPC；元数据和对象 key 存 MySQL。
- SQL 全部使用预编译参数，不拼接不可信输入。

### 4.2 `backend/shared/`

纯契约层，不包含基础设施实现：

| 内容 | 功能 |
|---|---|
| `error.h` / `result.h` | `ErrorCode`、`Error`、`Result<T>`、`Status` |
| `logging.h` | `ILogger` 日志端口 |
| `ports/cache.h` | `ICache`：Get/Set/Delete/Increment/Ping |
| `ports/object_storage.h` | 异步对象存储接口 |
| `ports/clock.h` / `random.h` | 可注入时钟和随机源 |
| `types/object_key.h` | 安全对象 key 生成/校验 |
| `request_context.h` | request id、user id、client ip 等请求上下文 |

### 4.3 `backend/platform/`

基础设施实现：

| 目录 | 功能 |
|---|---|
| `config/` | key=value 配置解析、环境变量密码、语义校验 |
| `logging/` | UTC 结构化日志、敏感字段脱敏 |
| `executor/` | 有界线程池，承接阻塞文件/哈希任务 |
| `mysql/` | bRPC MySQL 预编译语句、事务、错误映射 |
| `redis/` | bRPC Redis 缓存、原子 `INCR + EXPIRE` 限频计数 |
| `storage/` | POSIX 文件系统、原子本地对象存储、异步转同步桥接 |
| `migration/` | 迁移扫描、校验和、`schema_migrations`、`GET_LOCK` |
| `crypto/` | OpenSSL 随机数、SHA-256 |
| `time/` | 系统时钟 |

### 4.4 `backend/delivery/http/`

通用 HTTP 传输层：

- `GatewayCore`：request id、路由、认证钩子、错误映射、访问日志
- `Router`：路径/方法匹配、`:param`、404/405、`requires_auth`
- `GatewayService`：brpc `Controller` 适配器
- `json_object` / `json_reader` / `json_response`：统一 JSON 信封
- `multipart`：图片上传解析
- `query_string`：分页 query 解析
- `HealthHandler`：`/healthz`、`/readyz`

### 4.5 业务模块

每个业务模块统一分为：

```text
domain/         实体、值对象、业务校验
ports/          仓储/外部能力接口
application/    用例和业务规则
infrastructure/ MySQL/Redis/存储实现
delivery/http/  DTO 和 Handler
```

#### Identity

| 能力 | 说明 |
|---|---|
| 注册 | 用户名规范化、PBKDF2-HMAC-SHA256 密码哈希 |
| 登录 | 校验密码、创建 Session、返回 Bearer Token |
| 登出 | 撤销当前 Session |
| 当前用户/公开用户 | `/user/me`、`/users/{id}` |
| 资料修改 | 昵称、简介 |
| 登录限频 | Redis 原子计数，用户名 + 客户端 IP，默认 5 次/15 分钟 |
| Session 清理 | 维护线程删除过期 Session |

安全要点：数据库只存 token 的 SHA-256，不存明文 token；密码不写日志；限频失败关闭（Redis 不可用时登录 503）。

#### Media

| 能力 | 说明 |
|---|---|
| 上传 | multipart `file` 字段，限制 10 MiB |
| 格式校验 | JPEG/PNG/GIF/WebP 的 MIME、扩展名、magic bytes 一致 |
| 存储 | 服务端生成对象 key，先写临时文件再原子 rename |
| 查询 | 返回元数据和公网 URL |
| 下载 | 浏览器直接从 `/uploads/*` 读取原图；前端提供“下载原图”按钮，不经 bRPC |
| 完整性 | 对象 key 带图片扩展名，元数据存 SHA-256 和存储版本；提供检查/回填/迁移工具 |
| 删除 | 仅所有者；被笔记引用时返回 409 |
| 清理 | `CleanupOrphanMedia` 删除超过宽限期的无引用图片 |

#### Note

| 能力 | 说明 |
|---|---|
| 创建/编辑/删除 | 事务内维护 `notes` 和 `note_media` |
| 详情 | 笔记 + 有序媒体 ID；成功读取后 best-effort 增加 `view_count` |
| 列表 | 公开最新列表，`(created_at, id)` keyset 游标 |
| 用户列表 | 某一用户的笔记 |
| 排行榜 | 按点赞数或浏览数排序，返回点赞/评论汇总；游标分页可加载完整榜单 |
| 图片校验 | 通过 Media 公开查询验证归属和状态 |
| 性能 | 列表使用一条 `WHERE note_id IN (...)` 批量加载媒体，避免 N+1 |

约束：标题 1–120 bytes，正文最多 10000 bytes，最多 9 张图片。

#### Interaction

| 能力 | 说明 |
|---|---|
| 评论 | 列表、新增、删除（仅作者） |
| 点赞 | 幂等 PUT/DELETE，唯一键 `(user_id, note_id)` |
| 汇总 | 公开点赞数/评论数 |
| 点赞状态 | 登录用户的 `liked` + 总数 |
| 级联 | 删除笔记级联删除评论和点赞 |

评论内容最多 1000 bytes，按 `(created_at, id)` 从旧到新；当前评论列表没有游标分页。

### 4.6 `backend/app/`

Composition Root：

- `Application::Create`：创建 MySQL、Redis、LocalFileStorage、各模块仓储/用例/Handler，并注册路由
- `Application::Start`：启动 brpc Server，启动维护线程
- `Application::Stop`：停止维护线程、Server，再关闭哈希/存储线程池
- `MaintenanceService`：独立 `std::thread`，启动后执行一次，之后按
  `maintenance.interval_seconds` 周期执行
- `main.cpp`：加载配置、日志、Identity 配置、启停服务

### 4.7 `backend/tools/`

- `imagenote_migrate`：`up` / `status`，校验迁移 checksum，使用 MySQL `GET_LOCK`

### 4.8 前端模块

| 目录 | 功能 |
|---|---|
| `src/api/client.ts` | 统一解析 `{code,message,data,request_id}`，401 通知 |
| `src/api/auth.ts` | 注册/登录/登出/me/用户/资料 |
| `src/api/notes.ts` | 笔记列表/详情/创建/更新/删除、点赞/浏览排行 |
| `src/api/media.ts` | 图片上传/查询/删除 |
| `src/api/interactions.ts` | 评论/点赞/汇总 |
| `src/api/token.ts` | Bearer token 存 `sessionStorage` |
| `src/stores/auth.ts` | 登录态、`/me` 恢复、登录/登出 |
| `src/stores/users.ts` / `media.ts` | 用户/图片信息缓存 |
| `src/router/index.ts` | 页面路由、`requiresAuth`/`guestOnly` |
| `src/views/` | 首页（排行 + 最新流）、完整榜单、登录、注册、发布/编辑、详情、个人主页、404 |
| `src/components/` | Header、NoteCard、RankingEntry、ImageGrid（含灯箱）、StatePanel |
| `src/pixel-theme.css` | 像素风主题覆盖；Fusion Pixel 字体、硬边框、像素网格 |
| `public/fonts/` | Fusion Pixel 字体及 SIL OFL 1.1 许可证 |

前端 Token 存 `sessionStorage` 是 Phase 6 的明确折中；XSS 风险和 HttpOnly Cookie
迁移路径见 [`docs/adr/0006-frontend-token-storage.md`](docs/adr/0006-frontend-token-storage.md)。

视觉主题参考 [Pixelium Design](https://github.com/shika-works/pixelium-design) 的像素
设计语言，使用 Fusion Pixel 字体（SIL OFL 1.1，字体和许可证在
`frontend/public/fonts/`）。主题覆盖集中在 `frontend/src/pixel-theme.css`，不改变
页面结构和业务逻辑。

### 4.9 数据库

迁移文件：

```text
0002_identity_users.up.sql
0003_identity_sessions.up.sql
0004_media_objects.up.sql
0005_notes.up.sql
0006_note_media.up.sql
0007_comments.up.sql
0008_note_likes.up.sql
0009_media_storage_integrity.up.sql
0010_note_view_count.up.sql
```

主要表：`users`、`user_sessions`、`media_objects`、`notes`、`note_media`、`comments`、`note_likes`、`schema_migrations`。排名不单独建表，点赞/评论数从 MySQL 聚合，浏览数保存在 `notes.view_count`。

---

## 5. 编译环境

### 5.1 已验证工具链

| 组件 | 版本 |
|---|---|
| OS | Ubuntu 22.04.5 LTS |
| GCC/G++ | 11.4.0 |
| CMake | 3.22.1（最低 3.16） |
| Ninja | 1.10.1 |
| Apache bRPC | 1.18.0（源码构建） |
| Protobuf / protoc | 3.12.4 |
| gflags | 2.2.2 |
| LevelDB | 1.23 |
| OpenSSL | 3.0.2 |
| GoogleTest | 1.11.0 |
| clang-format | 14.0.0 |
| MySQL | 8.0.46（用户态，3307） |
| Redis | 8.x（6379） |
| Node / npm | v24.14.1 / 11.11.0（Node 20+ 可用） |
| Python | 3.10（压测/运维脚本，仅标准库） |

### 5.2 用户态依赖目录

本机没有免密 sudo，依赖安装在工程内：

```text
brpc-1.18.0/                         # bRPC 源码
brpc-1.18.0/build/output/include/    # brpc 头文件
brpc-1.18.0/build/output/lib/        # libbrpc.a / libbrpc.so
.deps/prefix/                        # protobuf、gflags、leveldb、GoogleTest、clang-format
.deps/root/                          # 解压的 Ubuntu 包，含 MySQL 二进制
.deps/mysql-data/                    # 本地 MySQL data、测试密码 test.env
```

这些目录都不提交 Git。全新机器需要按
[`README_build.md`](README_build.md) 和
[`docs/runbooks/toolchain.md`](docs/runbooks/toolchain.md) 准备依赖；或安装等价系统包。

### 5.3 `env.sh`

每次编译/运行前：

```bash
source ./env.sh
```

它导出：

- `BRPC_ROOT`、`BRPC_SRC`、`BRPC_BUILD`
- `BRPC_INCLUDE`、`BRPC_LIB`、`BRPC_DEPS`
- `PATH`（加入 `.deps/prefix/bin`）
- `LD_LIBRARY_PATH`（加入 `.deps/prefix/lib`）
- `CMAKE_PREFIX_PATH`、`PKG_CONFIG_PATH`

CMake 会把 bRPC 和 `.deps/prefix/lib` 写入 RUNPATH。若把可执行文件移出构建树，需要手动设置：

```bash
export LD_LIBRARY_PATH="$BRPC_LIB:$BRPC_DEPS/lib:$LD_LIBRARY_PATH"
```

---

## 6. 编译和测试

### 6.1 后端编译

```bash
cd /home/land/lllttt/bbrpc
source ./env.sh
./scripts/build.sh
```

`build.sh` 等价于：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j"$(nproc)"
```

主要产物：

```text
build/backend/app/imagenote_server
build/backend/tools/imagenote_migrate
build/tests/*
```

项目启用：

```text
-Wall -Wextra -Wpedantic -Werror
```

### 6.2 后端测试

```bash
source ./env.sh

# 单元测试
./scripts/test_unit.sh

# 真实 MySQL/Redis 集成测试；必须先加载测试环境
source ./.deps/mysql-data/test.env
./scripts/test_integration.sh
```

也可以直接：

```bash
ctest --test-dir build --output-on-failure -L unit
ctest --test-dir build --output-on-failure -L integration
```

注意：不加载 `.deps/mysql-data/test.env` 时，MySQL 集成测试会跳过；要得到真实
集成结果，先 `source` 该文件。脚本不会打印密码。

当前验证结果：

```text
CTest：39/39
  unit：32/32
  MySQL integration：6/6
  Redis integration：1/1
前端 Vitest：3 个测试文件 / 10 个用例
```

### 6.3 前端编译

```bash
cd /home/land/lllttt/bbrpc/frontend
npm install
npm run typecheck
npm test
npm run build
```

开发服务器：

```bash
npm run dev
# 或从仓库根目录
./scripts/start_all.sh
```

### 6.4 格式检查

```bash
./scripts/format_check.sh
```

使用 `.deps/prefix/bin/clang-format-14`，对项目 C++ 文件做
`clang-format --dry-run --Werror`。`http_demo/` 被排除。

---

## 7. 配置

### 7.1 主配置

```bash
cp config/imagenote.conf.example config/imagenote.conf
```

`config/imagenote.conf` 被 gitignore。主要配置：

```ini
server.port=8080
server.internal_port=8081
server.num_threads=0
server.max_concurrency=0
server.max_body_size=12582912

mysql.host=127.0.0.1
mysql.port=3307
mysql.database=imagenote
mysql.user=imagenote
mysql.connection_type=pooled

redis.host=127.0.0.1
redis.port=6379
redis.key_prefix=imagenote:dev:

storage.root=./var/uploads
storage.public_base_url=http://127.0.0.1:5173/uploads
storage.max_object_bytes=10485760

maintenance.interval_seconds=900
maintenance.orphan_media_age_seconds=86400
maintenance.batch_size=100
```

说明：

- 示例文件默认库名是 `imagenote`；本机现有 `config/imagenote.conf` 使用
  `imagenote_test` 作为本地测试库，迁移和 smoke 测试也基于该库运行。
- `storage.public_base_url` 开发时通常指向 Vite `5173`，生产指向 Nginx 域名。
- 本机如果要从另一台机器看图片，应改为 `http://<本机局域网IP>:5173/uploads`。
- `maintenance.interval_seconds=0` 关闭后台维护线程；非 0 时最小 60 秒。
- `server.max_body_size` 必须覆盖图片 10 MiB + multipart 开销。

### 7.2 密码

密码只从环境变量读取：

```bash
export IMAGENOTE_MYSQL_PASSWORD='...'
```

本地开发可直接从测试环境加载：

```bash
source ./.deps/mysql-data/test.env
export IMAGENOTE_MYSQL_PASSWORD="$IMAGENOTE_TEST_MYSQL_PASSWORD"
```

Redis 当前不支持 AUTH；`IMAGENOTE_REDIS_PASSWORD` 必须为空。

**不要把密码写进配置文件、README、日志或提交记录。**

### 7.3 Identity 配置

```bash
cp config/identity.conf.example config/identity.conf
```

```ini
session.ttl_seconds=604800
password.iterations=120000
password.hash_workers=2
password.queue_capacity=64
token.bytes=32
login.max_attempts=5
login.window_seconds=900
```

文件不存在时使用内置默认值；未知 key 会被拒绝。

---

## 8. 运行

### 8.1 一键启动（推荐）

```bash
cd /home/land/lllttt/bbrpc
./scripts/start_all.sh
```

默认：

```text
Vite：0.0.0.0:5173
后端：0.0.0.0:8080
内部 bRPC 运维端口：0.0.0.0:8081
MySQL：127.0.0.1:3307
Redis：127.0.0.1:6379
```

只在本机开放前端：

```bash
./scripts/start_all.sh --host 127.0.0.1
```

停止：

```bash
./scripts/stop_all.sh
./scripts/stop_all.sh --keep-deps
```

PID 和日志：

```text
var/run/imagenote/
var/log/imagenote/
```

系统 systemd 管理的 Redis 在 `stop_all.sh` 默认流程中会被保留并提示用
`sudo systemctl stop redis-server`；如果要让脚本完全管理 Redis，先执行一次该命令，
之后 `start_all.sh` 会启动项目自己的 Redis 实例。

### 8.2 首次运行数据库迁移

```bash
source ./.deps/mysql-data/test.env
export IMAGENOTE_MYSQL_PASSWORD="$IMAGENOTE_TEST_MYSQL_PASSWORD"

./build/backend/tools/imagenote_migrate \
  --config=config/imagenote.conf \
  --migrations_dir=migrations \
  --command=up
```

查看迁移状态：

```bash
./build/backend/tools/imagenote_migrate \
  --config=config/imagenote.conf \
  --migrations_dir=migrations \
  --command=status
```

### 8.3 手工启动后端

```bash
cd /home/land/lllttt/bbrpc
source ./env.sh
source ./.deps/mysql-data/test.env
export IMAGENOTE_MYSQL_PASSWORD="$IMAGENOTE_TEST_MYSQL_PASSWORD"

./build/backend/app/imagenote_server --config=config/imagenote.conf
```

### 8.4 前端开发

```bash
cd frontend
npm run dev
```

Vite 代理 `/api` 到 `127.0.0.1:8080`，开发期 `/uploads/*` 从
`../var/uploads` 提供（可用 `IMAGENOTE_UPLOAD_ROOT` 覆盖）。

### 8.5 生产构建

```bash
cd frontend
npm run build
```

产物 `frontend/dist/`。生产建议：

- Nginx 托管 `frontend/dist`
- `/api/` 反代到 bRPC `8080`
- `/uploads/` 直接 alias 到 `storage.root`
- `storage.public_base_url` 指向 Nginx 公网地址
- 参考 [`deploy/nginx/README.md`](deploy/nginx/README.md) 和
  [`deploy/nginx/imagenote.conf.example`](deploy/nginx/imagenote.conf.example)

Nginx 示例包含 SPA fallback、API 反代、登录/API 限流、安全响应头、上传静态服务和
仅本机可访问的 `stub_status`。本机可通过 `scripts/start_nginx.sh` 使用用户态 Nginx
（无需 sudo）；生产部署前仍必须在目标机执行 `nginx -t`。

---

## 9. API 一览

统一响应信封：

```json
{"code":0,"message":"ok","data":{},"request_id":"..."}
```

鉴权：`Authorization: Bearer <token>`。

| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/healthz` | 存活 |
| GET | `/readyz` | MySQL/Redis 就绪 |
| POST | `/api/v1/user/register` | 注册 |
| POST | `/api/v1/user/login` | 登录；限频时 429 |
| POST | `/api/v1/user/logout` | 登出（Bearer） |
| GET | `/api/v1/user/me` | 当前用户（Bearer） |
| GET | `/api/v1/users/{id}` | 公开用户 |
| PATCH | `/api/v1/user/profile` | 修改资料（Bearer） |
| POST | `/api/v1/images/upload` | 上传图片（Bearer，multipart `file`） |
| GET | `/api/v1/images/{id}` | 图片元数据/URL |
| DELETE | `/api/v1/images/{id}` | 删除图片（Bearer，所有者） |
| POST | `/api/v1/notes` | 创建笔记（Bearer） |
| GET | `/api/v1/notes?limit=&cursor=` | 最新笔记，游标分页 |
| GET | `/api/v1/notes/{id}` | 笔记详情；读取后增加浏览数 |
| PATCH | `/api/v1/notes/{id}` | 编辑笔记（Bearer，作者） |
| DELETE | `/api/v1/notes/{id}` | 删除笔记（Bearer，作者） |
| GET | `/api/v1/users/{id}/notes?limit=&cursor=` | 用户笔记 |
| GET | `/api/v1/rankings?sort=likes\|views&limit=&cursor=` | 点赞/浏览排行榜，游标分页 |
| GET | `/api/v1/notes/{id}/comments?limit=` | 评论列表 |
| POST | `/api/v1/notes/{id}/comments` | 新增评论（Bearer） |
| DELETE | `/api/v1/comments/{id}` | 删除评论（Bearer，作者） |
| GET | `/api/v1/notes/{id}/interactions` | 点赞/评论汇总 |
| GET | `/api/v1/notes/{id}/like` | 当前用户点赞状态（Bearer） |
| PUT | `/api/v1/notes/{id}/like` | 点赞（Bearer，幂等） |
| DELETE | `/api/v1/notes/{id}/like` | 取消点赞（Bearer，幂等） |

详细契约：

- [`docs/api/identity.md`](docs/api/identity.md)
- [`docs/api/media.md`](docs/api/media.md)
- [`docs/api/notes.md`](docs/api/notes.md)
- [`docs/api/interactions.md`](docs/api/interactions.md)
- [`docs/api/error-contract.md`](docs/api/error-contract.md)

---

## 10. 前端页面

| 地址 | 功能 |
|---|---|
| `/` | 首页：点赞/浏览排行 + 最新笔记流；`?rank=views` 可直达浏览榜，返回时恢复榜单位置 |
| `/rankings` | 完整榜单：点赞/浏览切换、20 条/页、加载更多、独立大卡片图文；`?sort=views` 直达浏览榜 |
| `/login` | 登录，支持 redirect |
| `/register` | 注册并自动登录 |
| `/notes/new` | 发布笔记（需登录） |
| `/notes/:id` | 详情、图片灯箱、原图下载、点赞、评论 |
| `/notes/:id/edit` | 编辑自己的笔记（需登录） |
| `/users/:id` | 用户主页、笔记列表、编辑自己的资料 |
| 其他 | 404 |

前端路由守卫只负责交互体验，真正的权限由后端校验。

Token 存储说明见
[`docs/adr/0006-frontend-token-storage.md`](docs/adr/0006-frontend-token-storage.md)。
当前使用 `sessionStorage`，尚未实现 HttpOnly Cookie/CSRF。

---

## 11. 脚本

| 脚本 | 用途 |
|---|---|
| `scripts/build.sh` | CMake + Ninja 编译全部后端目标和测试 |
| `scripts/test_unit.sh` | CTest `-L unit` |
| `scripts/test_integration.sh` | CTest `-L integration`（需先加载 test.env） |
| `scripts/format_check.sh` | clang-format 14 检查 |
| `scripts/smoke_phase1.sh` | 存活、就绪降级、request id、404/405、内部端口 |
| `scripts/smoke_identity.sh` | 注册/登录/资料/登出/限频 |
| `scripts/smoke_media.sh` | 图片上传/查询/删除/伪造图片 |
| `scripts/smoke_note.sh` | 笔记 CRUD/分页/媒体关联/浏览计数/排行及游标分页 |
| `scripts/smoke_interaction.sh` | 评论/点赞/级联 |
| `scripts/start_all.sh` | 启动 MySQL/Redis/后端/Vite；`--with-nginx` 同时启动本地 Nginx |
| `scripts/start_nginx.sh` | 用户态 Nginx：dist、API 反代、uploads、8088 |
| `scripts/stop_nginx.sh` | 停止项目内 Nginx |
| `scripts/stop_all.sh` | 停止服务（含 Nginx）；`--keep-deps` 保留 MySQL/Redis |
| `scripts/health_snapshot.sh` | 健康、bRPC、MySQL、Redis、系统快照 |
| `scripts/load_test.py` | HTTP 压测：read/me/detail/interactions/upload |
| `scripts/mysql_bench.sh` | mysqlslap notes 查询基准 |
| `scripts/soak_test.sh` | soak 包装，采样 RSS/线程/socket |
| `scripts/backup.sh` | MySQL dump + uploads + manifest + SHA256 |
| `scripts/restore.sh` | 校验并恢复；必须 `--yes` |
| `scripts/media_storage_tool.py` | 图片完整性检查、旧 key 迁移、SHA-256 回填 |

### 压测结果（本地 4 核 VM，作为基线）

```text
notes 列表 100 QPS：100% 成功，p95 3ms，p99 5ms
notes 列表 300 QPS：100% 成功，p95 3ms，p99 5ms
notes 列表 500 QPS：100% 成功，p95 3~4ms，p99 6~18ms
notes 列表 800 QPS：100% 成功，p95 4ms，p99 5ms
notes 列表 1000 QPS：100% 成功，p95 4ms，p99 6~8ms
登录态 /me 300 QPS：100% 成功，p95 3ms，p99 5ms
图片上传 20 QPS：100% 成功，p95 113ms，p99 166ms
```

这是本地小数据集、同一台机器上同时运行压测客户端和后端的结果，不是生产容量承诺。
500/800/1000 QPS 是连接池预热后的只读场景；1000 QPS 时后端 CPU 约占单核 35%，
但压测客户端也消耗 CPU。最初 300 QPS 曾出现 503 和 p99 1.5s，原因是 notes 列表的
`note_media` N+1 查询；已在
[`docs/adr/0009-notes-list-batching.md`](docs/adr/0009-notes-list-batching.md) 记录修复。

**冷启动风险**：服务刚启动时直接打 500 QPS，曾出现 MySQL
`Max_used_connections=152 > max_connections=151`，导致部分请求 503；预热后恢复正常。
生产部署应提高 MySQL `max_connections`（例如 300–500）、评估 bRPC 连接池参数，并在
正式流量前做预热/梯度加压。

### 容量评估

把“用户数”换算成 QPS：

```text
活跃用户数 ≈ QPS × 每个活跃用户两次请求的平均间隔秒数
```

按每个活跃用户平均 5 秒发起一次 API 请求（浏览、刷新、点赞等混合）：

| API QPS | 约活跃用户数 | 说明 |
|---:|---:|---|
| 100 | 500 | 保守 |
| 300 | 1,500 | 当前 4 核 VM 推荐持续基线 |
| 500 | 2,500 | 预热后已验证 |
| 800 | 4,000 | 只读场景已验证 |
| 1,000 | 5,000 | 只读小数据集上限探测，不作为生产承诺 |

如果用户平均 10 秒才发一次请求，活跃用户数翻倍；纯在线/挂机用户还会更多。

需要注意：

- `server.max_concurrency=200` 是**同时在途请求**的硬上限，不是用户数上限；
  压测分别使用了 64/128 个客户端连接。
- 写路径要单独评估：图片上传 20 QPS 已验证；笔记创建、评论、点赞涉及事务和写锁，
  未做高并发压测，不要直接套用只读 QPS。
- HTTPS 由 Nginx 终止后，TLS 握手/加解密会增加 CPU；应重新压测，不能直接沿用
  HTTP 数字。
- 生产建议先按 **300 QPS 持续读**规划，500 QPS 作为有余量目标，1000 QPS 仅作为
  只读压测参考。

### HTTPS 改造

可以，推荐 **Nginx 终止 TLS，bRPC 继续监听 127.0.0.1:8080 HTTP**，不要让 bRPC
直接面对公网。

仓库提供：

```text
deploy/nginx/imagenote-tls.conf.example
```

改造步骤：

1. 域名 A/AAAA 记录指向服务器。
2. 用 certbot/企业证书签发证书。
3. 使用 TLS 示例：80 → 443 跳转、TLS 1.2/1.3、HSTS、SPA fallback、
   `/api/` 反代、`/uploads/` 静态服务、登录/API 限流。
4. 修改 `storage.public_base_url=https://<域名>/uploads`。
5. 防火墙只开放 80/443；`8080`/`8081` 只允许本机或监控服务器访问。
6. 用 Nginx 后面的 HTTPS 入口重新跑压测和健康检查。
7. HSTS 在确认 HTTPS 正常后再开启；以后如果做 HttpOnly Cookie，必须加 `Secure`。

开发环境可以继续用 Vite HTTP；生产浏览器只访问 Nginx 443，避免混合内容。

---

## 12. 监控和运维

### 健康接口

```text
http://127.0.0.1:8080/healthz
http://127.0.0.1:8080/readyz
```

### bRPC 内置运维端口

```text
http://127.0.0.1:8081/status
http://127.0.0.1:8081/connections
http://127.0.0.1:8081/vars
http://127.0.0.1:8081/flags
http://127.0.0.1:8081/brpc_metrics?format=prometheus
```

注意：`8081` 无认证，绝不能直接暴露到公网。生产只允许本机/监控服务器访问；
外网只开放 Nginx 的 80/443。

### 监控示例

`deploy/monitoring/` 提供 Prometheus、blackbox_exporter 和告警规则示例：

```text
prometheus.yml.example
blackbox.yml.example
alerts.yml.example
```

它们只是模板，需要部署 exporter 并用 `promtool` 校验。当前机器没有运行
Prometheus/Grafana，也没有自研 Web 管理后台。

### 日志

```text
var/log/imagenote/backend.log
var/log/imagenote/frontend.log
var/log/imagenote/redis.log
.deps/mysql-data/error.log
```

### 健康快照

```bash
./scripts/health_snapshot.sh
```

### 备份与恢复

```bash
./scripts/backup.sh
IMAGENOTE_BACKUP_REMOTE=backup-host:/srv/photoNote ./scripts/backup.sh

./scripts/restore.sh --from var/backups/<timestamp> --yes
```

本地已完成一次备份、SHA256 校验、恢复到 `imagenote` 数据库和临时 uploads
目录的演练。异机复制/恢复仍需在目标环境执行。

更多操作细节见
[`docs/runbooks/operations.md`](docs/runbooks/operations.md)
和 [`docs/runbooks/development.md`](docs/runbooks/development.md)。

---

## 13. 设计决策文档

| ADR | 主题 |
|---|---|
| [0001](docs/adr/0001-phase-1-infrastructure.md) | Phase 1 基础设施 |
| [0002](docs/adr/0002-identity-authentication.md) | 登录、密码哈希、Token、Session |
| [0003](docs/adr/0003-media-upload-and-storage.md) | 图片上传和存储 |
| [0004](docs/adr/0004-note-pagination-and-media-association.md) | 笔记分页和媒体关联 |
| [0005](docs/adr/0005-comments-and-likes.md) | 评论和点赞 |
| [0006](docs/adr/0006-frontend-token-storage.md) | 前端 Token 存储 |
| [0007](docs/adr/0007-login-rate-limiting.md) | 登录限频 |
| [0008](docs/adr/0008-background-maintenance.md) | 后台维护和清理 |
| [0009](docs/adr/0009-notes-list-batching.md) | notes 列表批量加载 |
| [0011](docs/adr/0011-media-storage-integrity.md) | 媒体对象 key、SHA-256 和存储版本 |
| [0012](docs/adr/0012-pixel-ui-theme.md) | 像素风前端主题 |
| [0013](docs/adr/0013-note-view-ranking-and-lightbox.md) | 浏览计数、排行榜分页、完整榜单页和图片灯箱 |

---

## 14. 已知限制和后续工作

当前版本是可运行、可演示、具备基础运维能力的 **v0.1**，不是生产就绪版本。

剩余目标环境工作：

- 2–4 小时 soak 实际执行
- Nginx 图片 GET/静态文件压测
- 异机备份复制和恢复演练
- Prometheus/Grafana 实际部署和告警联调
- HttpOnly Cookie + CSRF 方案
- 多实例部署时共享维护调度
- 生产环境 systemd/容器化和 TLS 配置

开发环境临时约定：

- 前端 Token 存在 `sessionStorage`，要评估 XSS 风险。
- `start_all.sh` 默认 Vite 监听 `0.0.0.0`，只建议在可信局域网使用。
- `8080/8081` 不应直接暴露公网。
- 本地 MySQL 使用用户态 `.deps`，不是系统服务。
- `http_demo/` 只是独立的 bRPC 参考示例，不属于业务网关。

---

## 15. 相关文档

- [开发 runbook](docs/runbooks/development.md)
- [运维 runbook](docs/runbooks/operations.md)
- [工具链和依赖](docs/runbooks/toolchain.md)
- [架构分层](docs/architecture/phase1-layering.md)
- [实现计划](docs/architecture/implementation-plan.md)
- [数据库迁移说明](docs/database/migrations.md)
- [前端说明](frontend/README.md)
- [Nginx 示例说明](deploy/nginx/README.md)

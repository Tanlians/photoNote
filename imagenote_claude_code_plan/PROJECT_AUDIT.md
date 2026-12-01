# PROJECT_AUDIT.md — ImageNote Phase 0 仓库审计报告

- 审计日期：2026-11-30
- 审计范围：`/home/land/lllttt/imagenote_phase1/` 及其子目录（实际代码、构建环境、依赖、文档）
- 审计依据：`CLAUDE.md`、`CLAUDE_CODE_PLAN.md`、`START_HERE_CLAUDE_CODE.md`
- 审计性质：只读审计。未修改、删除或重构任何现有源码/脚本/配置；唯一新增文件为本报告。构建验证在 `/tmp` 下独立目录完成，未改动 `http_demo/build/`。

---

## 0. 结论摘要（TL;DR）

1. **计划中描述的 `imagenote_brpc` starter 并不存在。** 当前工作区没有注册/登录、笔记、评论、点赞、MySQL 连接池、图片上传或业务 Protobuf 合约代码。唯一的 C++ 工程是 `http_demo`，它只是一个 **263 行的静态文件服务器 + `/api/hello` 示例**。
2. **当前目录不是 Git 仓库。** 没有 `.git`、提交历史、分支或 `.gitignore`。这不满足 `CLAUDE.md` 中“检查 git status / 不覆盖用户改动”的前提，也是 Phase 0 最大的工程风险。
3. **业务功能实现度为 0%。** 对照计划中的 20 个 `/api/v1` 端点、7 张 MySQL 表、Identity/Media/Note/Interaction 四个业务模块、Vue 3 前端、Nginx、Redis 接入、图片存储、迁移、GTest/CTest，全部未实现。`http_demo` 不能算“部分实现的 ImageNote 后端”，只能算 **HTTP 静态服务雏形**。
4. **前端不是 Vue。** 只有一个自包含的 `public/index.html`（234 行，内联 CSS/JS），没有 `package.json`、Vue 3、TypeScript、Vite、Vue Router、Pinia 或 Vitest。
5. **基础设施现状：** MySQL 客户端库和 MySQL Server 均未安装；Redis Server 正在运行（`PONG`）且 `hiredis` 开发库已安装，但应用代码完全没有接入；图片存储、Nginx、systemd、迁移、备份、监控均为 0。
6. **工程基线可构建。** 在 `/tmp` 干净构建 `http_demo` 成功（exit 0，0 error，4 条均来自第三方 brpc 头文件的 warning）；现有 smoke 测试通过（PASS）。但 **CTest 无任何测试**，`clang-format`、GoogleTest 均未安装。
7. **真正的 Phase 1 是“从零搭分层骨架”，不是“迁移现有业务代码”。** 计划第 1 节列出的“已知缺口”（业务 proto 未注册、逻辑集中在 Gateway、condition_variable 连接池、SQL 字符串拼接、图片存储初版）在当前工作区 **均无可审计的代码对应物**，因此不能按“修旧代码”估算工作量。
8. **需要用户先确认三件事**：仓库根目录与 Git 初始化方式、MySQL 的安装/运行方式、GoogleTest/clang-format 的依赖获取方式。详见第 12 节。在这些确认前不应进入 Phase 1。

**审计结论：Phase 0 的“可构建、可运行”基线已实测成立，但“版本控制 + 自动化测试 + 目录/根路径”基线尚未建立。建议先完成一个很小的 Phase 0.5（见第 10 节），再进入 Phase 1。**

---

## 1. 审计范围与方法

实际执行的检查：

- 递归列出 `/home/land/lllttt/imagenote_phase1/` 目录（排除 brpc 源码内部细节、`.deps` 解包内容）。
- 阅读全部非第三方项目文件：`http_demo/server.cpp`、`demo.proto`、`CMakeLists.txt`、`build.sh`、`run.sh`、`test_smoke.sh`、`README.md`、`public/index.html`、`env.sh`、`build_brpc.sh`、`README_build.md`、`docs/superpowers/*`。
- 搜索 `imagenote`、`business.proto`、`composition_root`、`package.json`、`*.vue`、`vite.config.*`、`*.sql`、`migration`、`nginx`、`*.service`、`gtest` 等关键字。
- 检查 `git status` / `git log`。
- 记录工具链与依赖版本（编译器、CMake、Ninja、OpenSSL、Protobuf、gflags、LevelDB、Redis、hiredis、Node/npm、MySQL）。
- 在 `/tmp/imagenote_audit_build` 与 `/tmp/audit_build2` 做两次独立干净构建。
- 运行现有 `http_demo/test_smoke.sh`。
- 启动临时实例做额外协议与安全探测（HELLO、HEAD、POST、`/status`、symlink escape、编码穿越、双斜杠）。
- 用 `g++ -std=c++17` 单独编译 `server.cpp`，评估迁移成本。
- 执行 `ctest`、检查 `clang-format`、GoogleTest、MySQL/Docker/sudo 可用性。

未执行（因此标记为“未验证”）：

- MySQL 集成测试、Redis 集成测试（当前无任何接入代码）。
- brpc 自身单元测试（本机构建时 `BUILD_UNIT_TESTS=OFF`，未重新构建）。
- Vue/Vitest/E2E 测试（前端不存在）。
- 任何压测（k6/wrk/sysbench）、soak、备份恢复演练（均不存在）。

---

## 2. 仓库实际形态

### 2.1 目录清单（非第三方文件）

```text
/home/land/lllttt/imagenote_phase1/
├── brpc-1.18.0/                      # 第三方 brpc 源码（约 1.5 GB，含 build）
├── brpc-1.18.0.tar.gz                # 26 MB 第三方源码包
├── .deps/                            # 用户本地依赖（30 MB，从 Ubuntu deb 解包）
├── build_brpc.sh                     # brpc 构建脚本
├── env.sh                            # 设置 BRPC_INCLUDE/LIB、LD_LIBRARY_PATH 等
├── README_build.md                   # 本地依赖/brpc 构建说明
├── docs/superpowers/
│   ├── plans/2026-11-23-http-demo.md
│   └── specs/2026-11-23-http-demo-design.md
├── http_demo/                        # 唯一应用工程
│   ├── CMakeLists.txt
│   ├── server.cpp                    # 263 行
│   ├── demo.proto                    # 11 行，空消息 + 通用 service
│   ├── build.sh / run.sh
│   ├── test_smoke.sh                 # 唯一自动化验证（shell）
│   ├── README.md
│   ├── build/                        # 已有构建产物
│   └── public/index.html             # 234 行静态页面
├── imagenote_claude_code_plan/       # 规划文档（当前会话工作目录）
│   ├── CLAUDE.md
│   ├── CLAUDE_CODE_PLAN.md
│   ├── START_HERE_CLAUDE_CODE.md
│   └── PROJECT_AUDIT.md              # 本报告（新增）
└── imagenote_claude_code_plan_bundle.zip  # 仅含上面 3 个规划文档
```

### 2.2 关键事实

| 项目 | 结果 | 证据 |
|---|---|---|
| 是否为 Git 仓库 | **否** | `git status` / `git log` 均返回 `fatal: not a git repository`；全树无 `.git` |
| 是否存在 `imagenote_brpc` starter | **否** | 全 `/home/land/lllttt` 深度 5 搜索无 `business.proto`、`composition_root*`、`imagenote` 代码目录 |
| 是否存在 `backend/`、`proto/`、`migrations/`、`frontend/`、`tests/`、`deploy/` | **否** | 目录清单 |
| 是否存在 SQL/migration | **否** | `find` 无 `*.sql` / migration 文件 |
| 是否存在 Nginx/systemd 配置 | **否** | `find` 无相关文件 |
| 是否存在 Vue 工程 | **否** | 无 `package.json`、`*.vue`、`vite.config.*`、`tsconfig.json` |
| 是否存在 GoogleTest/CTest | **否** | `ctest` 输出 `No tests were found!!!`；无 `enable_testing`/`add_test`；系统无 gtest |
| 是否存在 clang-format | **否** | `which clang-format clang-format-14` 无结果；无 `.clang-format` |
| 是否存在 CI | **否** | 无 `.github/`、GitLab CI、Jenkinsfile |

### 2.3 仓库根目录歧义（必须先解决）

当前存在两个“根”：

- **代码与构建环境的实际根**：`/home/land/lllttt/imagenote_phase1/`（`env.sh`、brpc 源码、`.deps`、`http_demo` 都在这里）。
- **Claude Code 当前工作目录**：`/home/land/lllttt/imagenote_phase1/imagenote_claude_code_plan/`（只有规划文档）。

`CLAUDE_CODE_PLAN.md` 第 4 节要求仓库根目录包含 `CLAUDE.md`、`CMakeLists.txt`、`backend/`、`frontend/` 等。目前 `CLAUDE.md` 在子目录中；如果用户在父目录打开 Claude Code，它不会自动加载这份项目指令。进入 Phase 1 前必须明确：把 `bbrpc/` 作为仓库根（推荐，改动最小），还是在旁边新建独立 `imagenote/` 仓库并把构建环境指向父目录。**本审计不擅自移动文件。**

---

## 3. 构建系统、工具链与依赖

### 3.1 工具链

| 工具 | 版本 | 备注 |
|---|---|---|
| OS | Ubuntu 22.04.5 LTS | 内核 6.8.0-138-generic |
| GCC/G++ | 11.4.0 | 支持 C++17 |
| CMake | 3.22.1 | `http_demo` 声明 `3.16...3.28` |
| Ninja | 1.10.1 | `build.sh` 使用 |
| Make | 系统可用（未记录版本） | 非主要路径 |
| Node.js / npm | v24.14.1 / 11.11.0 | 前端尚未使用 |
| Git | 2.34.1 | 已安装，但仓库未初始化 |
| Docker/Podman | **未安装** | 无法用容器跑 MySQL |

### 3.2 依赖版本与来源

| 依赖 | 版本 | 来源/位置 | 状态 |
|---|---|---|---|
| Apache bRPC | 1.18.0 | `brpc-1.18.0/` 源码，`build/output/{include,lib}` | 已编译；`libbrpc.so` 112 MB、`libbrpc.a` 315 MB；`BUILD_UNIT_TESTS=OFF` |
| Protobuf / protoc | 3.12.4 | `.deps/prefix`（Ubuntu 22.04 deb 解包，用户态） | 可用；CMake 实际找到该版本 |
| gflags | 2.2.2-2 | `.deps/prefix`（deb 解包） | 可用 |
| LevelDB | 1.23-3build1 | `.deps/prefix`（deb 解包） | 可用（brpc 链接需要） |
| OpenSSL | 3.0.2 | 系统 `/usr/lib/x86_64-linux-gnu` | 可用 |
| zlib | 1.2.11 | 系统 | 可用 |
| hiredis | 0.14.1 | 系统 `libhiredis-dev` | 已安装，应用未使用 |
| Redis Server | 8.0.6（`/usr/local/bin`）与 8.6.2（`/usr/bin`，包版本 6:8.6.2） | 系统 | 正在运行，`redis-cli ping` 返回 `PONG` |
| MySQL Server | **未安装** | — | `which mysqld/mysql` 无结果；无 mysql/mariadb dpkg 包 |
| MySQL client 库 | **未安装** | — | `/usr/include/mysql` 不存在；`ldconfig` 无 `libmysqlclient` |
| MySQL apt 候选 | 8.0.46-0ubuntu0.22.04.5 | Ubuntu 仓库 | 有候选，但 `sudo` 需要密码，无法直接安装 |
| GoogleTest | **未安装** | — | 无 `/usr/include/gtest`、无 `libgtest*`；apt 候选 1.11.0 |
| clang-format | **未安装** | — | apt 候选 1:14.0 |
| RapidJSON / nlohmann / jsoncpp | **未安装** | — | 应用当前手写 JSON |

> 注意：计划第 12 节参考 MySQL 8.4 手册，但本机 apt 仓库候选是 MySQL **8.0.46**。若必须 8.4，需要额外软件源或官方二进制；这是一个待确认项（见第 12 节）。

### 3.3 构建配置现状（`http_demo/CMakeLists.txt`）

- `project(http_demo CXX)`，**`CMAKE_CXX_STANDARD 14`**，而计划要求 **C++17**。
- `-Wall -Wextra -Wno-unused-parameter`；无 `-Werror`；无 sanitizer。
- 通过 `find_package(Protobuf REQUIRED)` / `find_package(OpenSSL REQUIRED)` / `find_package(ZLIB REQUIRED)`，但 **没有版本约束**。
- gflags、LevelDB 用 `find_path`/`find_library` 手工查找；brpc 只查 `BRPC_LIB_DIR`。
- 依赖环境来自 `source ../env.sh`：设置 `CMAKE_PREFIX_PATH`、`LD_LIBRARY_PATH`、`PATH` 等。不 source 时 `protoc` 会因找不到 `libprotoc.so.23` 失败（已实测）。
- 无 `enable_testing()`、无 `add_test()`、无 GTest target、无 install target、无 `CMAKE_EXPORT_COMPILE_COMMANDS`（http_demo 自身）。
- 动态链接：`ldd` 显示依赖 `libbrpc.so`、`libgflags.so.2.2`、`libprotobuf.so.23`、`libleveldb.so.1d`，均来自工程内路径；离开 `env.sh` 的运行环境不可移植。

### 3.4 实际构建与测试结果

| 检查 | 命令（摘要） | 结果 |
|---|---|---|
| 干净配置 | `cmake -S http_demo -B /tmp/imagenote_audit_build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo` | **成功**；GCC 11.4.0；Protobuf 3.12.4；OpenSSL 3.0.2；ZLIB 1.2.11 |
| 干净构建 | `cmake --build /tmp/imagenote_audit_build -j$(nproc)` | **成功，exit 0**；0 error；4 warning（2 条 protobuf `ByteSize()` deprecated、2 条 brpc 头文件 `-Waligned-new`，均来自第三方头文件，非 demo 代码） |
| 第二次独立构建 | `/tmp/audit_build2` | **成功，exit 0**；`WARNINGS=4 ERRORS=0` |
| Smoke 测试 | `cd http_demo && ./test_smoke.sh` | **PASS**：`PASS: static page, API, 404 and traversal checks`，exit 0 |
| CTest | `ctest --test-dir http_demo/build` | **No tests were found!!!** |
| C++17 迁移预检 | `g++ -std=c++17 ... -c http_demo/server.cpp` | **编译通过**，仅 2 条 brpc 头文件 deprecated 警告；说明切 C++17 风险低 |
| 额外协议探测 | 临时实例 `--port=18081` | 见 4.3 |
| 依赖安装可行性 | `sudo -n true` / `which docker` | sudo 需要密码；无 Docker/Podman |

> 构建告警说明：切到 C++17 后 `-Waligned-new` 两条会消失（对象池使用 over-aligned new）；剩余为 brpc 头文件对旧 protobuf API 的 deprecated 警告，可通过系统性 `-Wno-deprecated-declarations`（仅第三方头）或升级依赖处理，不建议 `-Werror` 全局压制。

---

## 4. 现有 C++ 后端分析（`http_demo/server.cpp`）

### 4.1 结构

单文件、单类、单方法：

- `FrontendServiceImpl : httpdemo::FrontendService`，实现 `default_method`。
- 通过 `ServerOptions::http_master_service = new FrontendServiceImpl(root)` 接管 **所有** HTTP 请求。
- 路由逻辑直接写在 handler 中：
  - `GET/HEAD /api/hello?name=...` → 手写 JSON `{"message":...,"server_time":...}`。
  - 其他路径 → 从 `public/` 读取静态文件；`/` → `index.html`；目录 → 尝试 `index.html`。
  - 非 `GET/HEAD` → 405。
- 工具函数：`HasParentSegment`、`IsWithinRoot`、`ReadFile`、`LowerExtension`、`ContentTypeFor`、`JsonEscape`、`CurrentTime`、`SendError`。
- `main`：gflags（`--port`、`--root`、`--idle_timeout_s`）→ `realpath` 校验根目录 → 启动 brpc Server → `RunUntilAskedToQuit()`。

`demo.proto`：

```proto
syntax="proto2";
package httpdemo;
option cc_generic_services = true;
message HttpRequest {};
message HttpResponse {};
service FrontendService {
  rpc default_method(HttpRequest) returns (HttpResponse);
};
```

这与 ImageNote 业务合约无关；没有 `business.proto`、没有 Identity/Note/Media/Interaction service，也没有 HTTP 网关的显式 RPC 合约。

### 4.2 与计划目标的关系

| 计划能力 | 当前对应物 | 判定 |
|---|---|---|
| bRPC HTTP 入口 | `http_master_service` + 单 handler | **雏形存在**，但无路由框架/中间件/请求上下文 |
| HTTP 只做协议适配 | handler 同时做静态文件 IO、路由、JSON 拼接、错误输出 | **边界不符合**：业务/传输/基础设施全混在一个方法中 |
| 业务模块 | 无 | 0% |
| Application Use Case | 无 | 0% |
| Repository/Cache/Storage ports | 无 | 0% |
| Protobuf 业务合约 | 无（只有空消息 demo） | 0% |
| 统一错误码/request_id/data 信封 | 无；错误是纯文本 | 0% |
| 图片经 Nginx/静态服务 | 仅 demo 静态文件；没有上传，也没有 Nginx | 0% |

**结论：`http_demo` 是一个可工作的 bRPC 静态 HTTP 示例，不是 ImageNote 后端。**

### 4.3 实测行为

| 请求 | 实测结果 | 评价 |
|---|---|---|
| `GET /api/hello?name=Alice` | 200，`{"message":"Hello, Alice!","server_time":"2026-11-30 17:28:21"}` | 正常 |
| `HEAD /` | 200，`Content-Length: 7269`，无 body | 正常 |
| `POST /api/hello` | 405 | 正常（但未返回 `Allow` 头） |
| `GET /status` | 404 | 因为 master service 接管全部请求，brpc 内置 `/status`、`/vars` 不可用 |
| `GET /escape`（public 内 symlink 指向 `/etc/passwd`） | 403，未泄漏 | `realpath` + 根目录前缀校验有效 |
| `GET /%2e%2e/etc/passwd`（`--path-as-is`） | 404，未泄漏 | 未绕过 |
| `GET //etc/passwd` | 404 | 未绕过 |
| `GET /../etc/passwd`（smoke 测试） | 非 200，未泄漏 | 已覆盖 |
| 不存在路径 | 404 | 正常 |
| `public/` 内目录 | 自动尝试 `index.html` | 正常 |

### 4.4 静态文件安全实现评价

做得正确的部分：

- 拒绝 NUL 与 `..` 路径段。
- `realpath` 规范化目标，再用 `IsWithinRoot` 校验；**symlink 逃逸实测被 403 拦截**。
- 仅允许普通文件；目录只尝试 `index.html`。
- 只允许 GET/HEAD。
- 根目录在启动时 `realpath` 并校验为目录。

局限/风险（对 demo 可接受，对生产不可直接沿用）：

- `realpath → stat → open` 之间存在 TOCTOU 窗口；生产上传目录若可被低权限进程写入，需改用 `openat`/`O_NOFOLLOW`/文件描述符校验。
- 未禁止 dotfile；若 `public/` 被误放入 `.env`、备份文件等会被直接提供。
- 无 Range、压缩、ETag/Last-Modified、缓存策略；生产应由 Nginx 负责。
- 每次请求把整个文件读入 `std::string`（`ostringstream`），多份拷贝；大图/并发下内存放大明显。
- MIME 表没有 `webp`/`avif` 等现代图片格式。
- `CurrentTime()` 使用 `localtime_r`，是本地时区；计划要求存储/接口使用 UTC。
- 错误响应是纯文本，不是计划要求的 JSON 错误信封；无 `request_id`。
- `ReadFile` 无大小上限；虽然静态文件通常可控，但不应成为上传/下载路径。
- `new FrontendServiceImpl` 由 brpc Server 接管所有权；这是 bRPC 的 API 用法，但缺少显式注释/RAII 包装（便于审计）。

### 4.5 bthread / 阻塞风险

当前 handler 在 bthread worker 上直接执行：

- `realpath`、`stat`、`ifstream` 读文件（同步阻塞 IO）。
- 只有静态文件，规模小，暂不构成事故；但**这正是计划明确警告的模式**。Phase 1 的 MySQL/Redis/文件存储必须设计为 bthread 友好：
  - 专用 DB executor / 有界线程池 + 异步回调，或评估 bRPC 自带 MySQL/Redis 客户端是否非阻塞；
  - 不允许在 bthread worker 上 `std::condition_variable::wait`、同步 `recv`、长文件 IO；
  - 所有池、队列、上传并发必须有上限、超时、错误处理和监控。

---

## 5. 前端现状

- `http_demo/public/index.html`：234 行、7,269 字节；深色渐变卡片 + 输入框 + 按钮；`fetch('/api/hello')` 显示 JSON；请求中/成功/失败状态。
- 无构建步骤；无外部 CDN/字体；离线可用。
- **没有** `package.json`、`node_modules`、`src/`、Vue 3、TypeScript、Vite、Vue Router、Pinia、API client、页面/组件、Vitest、E2E。
- Node 24.14.1 / npm 11.11.0 可用，但尚未选择 Vue 工具链版本；Vite/Vue 对新 Node 的兼容性需在 Phase 6 按官方文档确认，不能凭记忆假设。

**判定：Phase 6 前端实现度 0%。** 现有页面只能作为“静态托管能力”的演示，不是产品前端。

---

## 6. 基础设施接入现状

### 6.1 MySQL

- Server：未安装（`which mysqld` 无结果；dpkg 无 mysql/mariadb 包）。
- Client 开发库：未安装（无 `/usr/include/mysql`；`ldconfig` 无 `libmysqlclient`）。
- 应用代码：无连接、无 pool、无 prepared statement、无 repository、无 schema、无 migration。
- apt 候选：MySQL 8.0.46；`sudo` 需要密码；无 Docker/Podman。
- **这是 Phase 1/2 的硬前置条件**：没有 MySQL 客户端库，连“编译一个 MySQL adapter”都做不到；没有 Server，集成测试无法运行。

### 6.2 Redis

- Redis Server 正在运行（`redis-cli ping` → `PONG`）；`/usr/local/bin/redis-server` 为 8.0.6，`/usr/bin/redis-server` 为 8.6.2。
- `hiredis` 0.14.1 开发库已安装。
- 应用代码：**零接入**。没有 cache port、key schema、TTL、失效策略、限流/计数。
- 计划要求 Redis 只做可重建缓存；后续必须明确 hiredis 还是 bRPC 自带 Redis 客户端（见第 12 节）。

### 6.3 图片/对象存储

- 无 `uploads/` 目录、无 `IObjectStorage`/`IFileStorage`、无 `LocalFileStorage`、无 S3 适配器。
- 无上传解析、无 magic bytes/MIME/大小校验、无随机 key、无原子 rename、无失败清理、无未引用图片清理。
- 计划中的“本地文件系统先、S3 后”完全未开始。

### 6.4 Nginx / 部署

- 无 Nginx 配置、无 systemd unit、无 TLS、无限流、无反向代理、无静态图片路由。
- 目前 demo 由 bRPC 直接提供静态文件，这与计划“图片 GET 由 Nginx 提供，不经 bRPC”的边界相反；生产入口尚未建立。

### 6.5 可观测性 / 运维

- 无结构化日志、无 request_id、无访问日志、无 bvar/Prometheus、无健康检查、无备份、无迁移工具。
- `http_master_service` 接管所有请求后，brpc 内置 `/status`、`/vars` 在本端口不可用；如需保留应使用 `internal_port`（demo README 已提到，但未配置）。
- 无日志脱敏策略实现（计划要求密码/token/上传内容不得入日志）。

---

## 7. 对照 `CLAUDE_CODE_PLAN.md` 的实现矩阵

状态定义：**已实现**（可直接使用）/ **部分**（有雏形但不符合目标边界）/ **未实现**（无代码/无配置）/ **阻塞**（缺外部前提）。

| # | 计划项 | 目标阶段 | 当前状态 | 证据 / 缺口 |
|---|---|---|---|---|
| 1 | 仓库、Git、基线 | Phase 0 | **阻塞** | 非 Git 仓库；无提交历史；无法执行 CLAUDE.md 要求的 git status |
| 2 | CMake 可构建 | Phase 0 | **部分** | demo 可构建；C++14 非 17；无 CTest/GTest/clang-format |
| 3 | C++17 模块化单体骨架 | Phase 1 | **未实现** | 只有单文件 demo；无 backend/ 分层目录 |
| 4 | Composition Root / 配置 / 日志 / request_id | Phase 1 | **未实现** | 仅 gflags；无日志封装/请求上下文 |
| 5 | Result/Error、分页类型 | Phase 1 | **未实现** | 错误为纯文本 |
| 6 | MySQL Prepared Statement + 连接池 | Phase 1 | **阻塞** | 无代码；无 MySQL 客户端库/Server |
| 7 | Redis cache adapter | Phase 1 | **未实现** | 服务已运行，应用零接入 |
| 8 | `IObjectStorage` + `LocalFileStorage` | Phase 1 | **未实现** | 无接口/实现/测试 |
| 9 | Migration 工具 + 初始 schema | Phase 1 | **未实现** | 无 migrations/、无 SQL |
| 10 | Identity：注册/登录/登出/me/资料 | Phase 2 | **未实现** | 无代码、无 API、无表 |
| 11 | 密码安全哈希 / Token hash / 限频 | Phase 2 | **未实现** | 无代码；哈希库选型未定 |
| 12 | Media：上传/校验/元数据/URL/删除 | Phase 3 | **未实现** | 无上传路由、无存储、无表 |
| 13 | Note：发布/编辑/删除/详情/列表/用户笔记/多图 | Phase 4 | **未实现** | 无代码 |
| 14 | Interaction：评论/点赞/取消/幂等/唯一约束 | Phase 5 | **未实现** | 无代码 |
| 15 | Feed：最新流（简单查询） | Phase 4/后续 | **未实现** | 无代码 |
| 16 | Vue 3 + TS + Vite + Router + Pinia | Phase 6 | **未实现** | 仅静态 HTML；无 npm 工程 |
| 17 | 20 个 `/api/v1` 端点 | Phase 2–5 | **0 / 20** | 仅 `GET /api/hello`（非 v1、非业务） |
| 18 | 7 张 MySQL 表与索引 | Phase 1–5 | **0 / 7** | `users`、`user_sessions`、`media_objects`、`notes`、`note_media`、`comments`、`note_likes` 均无 |
| 19 | 游标分页、事务、唯一约束 | Phase 2–5 | **未实现** | 无 SQL/仓储 |
| 20 | Nginx 入口/TLS/限流/静态图片 | Phase 3/7 | **未实现** | 无 deploy/nginx |
| 21 | systemd/部署/备份/恢复演练 | Phase 7 | **未实现** | 无相关文件 |
| 22 | 统一 JSON 响应（code/message/data/request_id） | 全局 | **未实现** | 手写 hello JSON；错误为纯文本 |
| 23 | 业务 Protobuf 合约 | Phase 1–5 | **未实现** | 仅 `demo.proto` 空消息 |
| 24 | 单元/集成/API 测试（GoogleTest/CTest） | Phase 0+ | **未实现** | 仅 1 个 shell smoke |
| 25 | 前端测试（Vitest/E2E） | Phase 6 | **未实现** | 无前端工程 |
| 26 | 压测（k6/wrk/sysbench）、soak | Phase 7 | **未实现** | 无脚本/无报告 |
| 27 | 监控指标、日志脱敏、错误率/SLA | Phase 7 | **未实现** | 无相关代码 |
| 28 | 文档：api/database/adr/runbooks | 全局 | **未实现** | 仅 demo 设计/实现计划 |
| 29 | 路径穿越防护（静态文件） | — | **已实现（demo 范围）** | 实测 400/403/404，无泄漏 |
| 30 | 静态文件 MIME / 404 / 405 | — | **已实现（demo 范围）** | 实测通过 |

### 7.1 与计划“已知情况”的逐条核对

计划第 1 节说仓库“可能包含”旧 starter，并列出已知缺口。实际核对：

| 计划中的“已知缺口” | 实际 |
|---|---|
| `business.proto` 未全部实现/注册 | **不存在 `business.proto`**；只有空 demo proto |
| 业务逻辑集中在 HTTP Gateway | **不存在业务逻辑**；只有静态文件 + hello |
| 连接池使用 `std::condition_variable` | **不存在连接池** |
| SQL 层字符串转义 | **不存在 SQL 层** |
| 图片存储初版本地目录、需安全 key/原子写入 | **不存在图片存储** |
| 第一版工程非生产就绪 | 成立，但原因不是“旧代码有债”，而是“业务代码尚未存在” |

**这意味着 Phase 1 的工作量应按“新建骨架”估算，而不是“重构旧业务”。**

---

## 8. 架构与边界评估

### 8.1 目标依赖方向（计划第 2、9 节）

```text
Delivery (HTTP/RPC)  ->  Application Use Cases  ->  Domain
                              |                       ^
                              v                       |
                         ports/interfaces  <---- Infrastructure adapters
                                                   (MySQL / Redis / LocalFS / S3)
```

规则：Domain 不依赖 bRPC/HTTP/MySQL/Redis/RapidJSON/文件系统；Application 只依赖 Domain 与 ports；Infrastructure 实现 ports；Delivery 只做协议适配、校验、认证上下文、调用 Use Case、编码响应；模块间只走公开 Facade/Query interface。

### 8.2 当前实际依赖

```text
main() ──> FrontendServiceImpl (brpc) ──> realpath/stat/ifstream (文件系统)
                    │
                    └──> 手写 JSON / MIME / 错误文本
```

- 没有 Domain、Application、ports、Infrastructure 任何一层。
- 传输层直接做文件系统 IO 和序列化，属于“Delivery + Infrastructure + 序列化”混合。
- 没有模块间依赖，因为还没有模块。
- 因此**当前不存在对计划的“依赖方向违规”**（无层可违规），但 demo 的写法如果被直接扩展，会自然演化成计划最担心的“业务逻辑集中在 Gateway”。

### 8.3 结构性评估

| 维度 | 评估 |
|---|---|
| 模块化单体 | 未开始；需要从零建立 `backend/modules/{identity,media,note,interaction}` |
| 端口/适配器 | 未开始；MySQL/Redis/Storage 都需要 ports |
| Composition Root | 未开始；目前 `main` 直接 new service |
| 协议边界 | `http_master_service` 是合理的网关接管方式，但单 handler 无路由表；未来需拆出 router/middleware |
| 业务合约 | 空 proto；无版本化 API 契约 |
| 配置 | gflags 足够 demo；生产需要文件 + 环境变量 + 校验 + 敏感项处理 |
| 错误处理 | 无统一模型；无错误码；无 request_id |
| 可观测性 | 内置服务被屏蔽；无 bvar/metrics/logging |
| 并发模型 | 静态文件同步 IO 在 bthread 上；未来 DB/Redis/上传必须重新设计 |
| 资源边界 | 无请求体大小、上传大小、并发、队列、超时配置 |
| 安全 | 仅有静态路径穿越防护；无认证/授权/限流/TLS/CORS/安全头/上传校验 |
| 部署 | 无 Nginx/systemd/备份；单机单点 |

---

## 9. 技术债务与风险清单

严重度：**P0 = 阻塞下一步**；**P1 = 高，进入 Phase 1/2 前必须处理**；**P2 = 中，可在对应阶段处理**。

| ID | 严重度 | 问题 | 影响 | 建议 |
|---|---|---|---|---|
| R1 | **P0** | 不是 Git 仓库，无历史/分支/.gitignore | 无法审计改动、无法回滚、无法保证“不覆盖用户修改”；Phase 0 验收项缺失 | 先决定根目录并 `git init`；加入严格 `.gitignore`；做基线提交 |
| R2 | **P0** | 计划假设的 `imagenote_brpc` starter 不存在 | 工作量/风险被低估；Phase 1 是全新脚手架 | 按 greenfield 重新排期；不要把 demo 当业务基础 |
| R3 | **P0** | MySQL Server 与客户端库均未安装；无 sudo/Docker | Phase 1 的 MySQL adapter 无法编译；Phase 2 集成测试无法运行 | 用户确认安装方式（见 12）；在此之前只做 ports + fake + 单元测试 |
| R4 | **P0** | 仓库根目录不明确（文档在子目录，代码在父目录） | Claude Code 可能读不到 CLAUDE.md；目录规划无法落地 | 明确单一仓库根；把规划文档放到根；再建 backend/frontend 等目录 |
| R5 | **P1** | C++14，而计划要求 C++17 | 与计划不一致；部分现代写法/库不可用；aligned-new 警告 | Phase 0.5 切 C++17（已预检通过） |
| R6 | **P1** | 无 CTest/GoogleTest；唯一测试是 shell smoke | 无法做单元/集成回归；违反“新用例需测试” | Phase 0.5 建 GTest + CTest；先给现有静态路由补最小测试或标记为 demo |
| R7 | **P1** | 构建依赖用户态 deb 解包 + `LD_LIBRARY_PATH`，无版本锁文件/CI | 环境不可移植、不可复现；新机器/CI 构建困难 | 记录工具链清单；提供 bootstrap 脚本；长期改用系统包/容器/CI 缓存 |
| R8 | **P1** | bthread worker 上同步文件 IO；无 DB/Redis 并发设计 | 未来 QPS 上升会阻塞 worker，尾延迟恶化 | Phase 1 明确 DB/Redis/Storage 的 bthread 友好策略；禁止 condition_variable 阻塞等待 |
| R9 | **P1** | 无请求体/上传大小、并发、队列、超时限制 | DoS/内存放大/线程耗尽风险 | 网关层与上传层显式限额；brpc ServerOptions 配置；Nginx 限流 |
| R10 | **P1** | `http_master_service` 屏蔽 brpc 内置 `/status`、`/vars` | 无运行时观测；排障困难 | 配置 `internal_port` 或独立管理端口；Phase 1 接入 metrics/logging |
| R11 | **P1** | 无统一错误模型、request_id、结构化日志、脱敏 | 客户端错误体验差；无法追踪；有敏感信息泄漏风险 | Phase 1 建 Result/Error、request context、日志封装与脱敏 |
| R12 | **P1** | 静态文件整文件读入内存、无 Range/缓存/压缩 | 大文件/并发下内存与延迟不可控；与 Nginx 边界冲突 | 生产静态/图片交给 Nginx；bRPC 不承担图片下载 |
| R13 | **P2** | Protobuf 3.12.4 较旧（2020 年） | 缺少新特性/修复；与未来工具链兼容性风险 | 评估升级；先记录版本；不在 Phase 1 擅自升级 |
| R14 | **P2** | 无 JSON 库，手写拼接/转义 | 复杂请求/响应易错；重复实现 | Phase 1 评估 RapidJSON 或现有库；统一封装，Domain 不依赖 |
| R15 | **P2** | `localtime_r` 本地时区 | 与计划 UTC 存储不一致 | 业务时间统一 UTC；仅展示层转换 |
| R16 | **P2** | 静态服务未禁 dotfile、TOCTOU 窗口 | 误放敏感文件可能被读取；本地竞态 | 生产静态根最小化；上传目录用 `openat`/`O_NOFOLLOW`；Nginx 规则 |
| R17 | **P2** | 无 `webp/avif` MIME、无 `Allow` 头、无 CORS/安全头 | 兼容性/规范性问题 | 网关层补齐；Nginx 统一安全头 |
| R18 | **P2** | 磁盘余量有限（根分区 80%，约 12 GB 可用），brpc 源码树约 1.5 GB | 构建、MySQL 数据、图片、日志增长可能挤爆磁盘 | 规划数据盘/清理策略；图片与 DB 备份异机；监控磁盘 |
| R19 | **P2** | 依赖版本/API 未锁定（CMake 无版本约束） | 换机后版本漂移 | 在 runbook/CMake 中记录最低版本；CI 固定镜像 |
| R20 | **P2** | 无 API 文档、DB 文档、ADR、runbook | 前后端契约不一致；运维无依据 | Phase 1 起在 `docs/api`、`docs/database`、`docs/adr` 增量维护 |

---

## 10. 模块依赖关系与推荐后续开发顺序

### 10.1 目标模块依赖（Phase 1 之后）

```text
                         ┌──────────────────────────────┐
                         │  Delivery: HTTP Gateway      │
                         │  (parse/validate/auth ctx,   │
                         │   call use cases, encode)    │
                         └──────────────┬───────────────┘
                                        │
              ┌─────────────────────────┼─────────────────────────┐
              v                         v                         v
     ┌─────────────────┐      ┌─────────────────┐      ┌─────────────────┐
     │ Identity App    │      │ Media App       │      │ Note/Interaction │
     │ (register/login)│      │ (upload/delete) │      │ App use cases    │
     └────────┬────────┘      └────────┬────────┘      └────────┬────────┘
              │                        │                        │
              v                        v                        v
     ┌─────────────────┐      ┌─────────────────┐      ┌─────────────────┐
     │ Identity Domain │      │ Media Domain    │      │ Note/Interaction │
     └────────┬────────┘      └────────┬────────┘      │ Domain           │
              │                        │               └────────┬────────┘
              └───────────┬────────────┴────────────────────────┘
                          v
              ┌───────────────────────────┐
              │ Ports: Repository / Cache │
              │        / Storage          │
              └─────────────┬─────────────┘
                            v
              ┌───────────────────────────┐
              │ Infrastructure adapters   │
              │ MySQL / Redis / LocalFS   │
              └───────────────────────────┘
```

模块间规则：

- **Identity** 提供认证上下文/会话校验端口；Media、Note、Interaction 只依赖其公开接口，不访问 Identity 的 Repository。
- **Media** 不依赖 Note；**Note** 依赖 Media 的查询/校验端口来关联 `media_id`（先上传后发布）。
- **Interaction** 依赖 Note 的存在性/可见性查询端口；不直接查 `notes` 表。
- **Feed**（后续）是查询/聚合能力，读取 Note + Interaction 的公开查询接口，不把推荐算法塞进 Note Domain。
- **Delivery** 只依赖各模块的 Application Facade；**Infrastructure** 只实现 ports；Composition Root 负责装配。
- 共享代码仅限稳定、真正跨模块的 `shared/{result,error,pagination,types}`；不建大杂烩 `common`。

### 10.2 推荐开发顺序

严格遵循计划“一次一个可验收阶段”，但在 Phase 1 前插入一个很小的 **Phase 0.5 工程基线**（因为当前缺 Git/CTest/C++17/根目录）。

#### Phase 0.5 — 工程基线（新增，建议 1–2 天）

1. **确定仓库根**（推荐 `/home/land/lllttt/imagenote_phase1/` 作为根，或新建 `imagenote/`；见 12.1）。
2. `git init`；编写 `.gitignore`，至少排除：
   - `brpc-1.18.0/`、`brpc-1.18.0.tar.gz`
   - `.deps/`
   - `**/build/`、`**/CMakeFiles/`、`CMakeCache.txt`
   - `*.log`、`uploads/`、`.env`、本地数据库文件
   - `imagenote_claude_code_plan_bundle.zip`
3. 把 `CLAUDE.md`、`CLAUDE_CODE_PLAN.md` 放到仓库根（保留规划子目录作为来源亦可，但根必须有）。
4. 切 C++17；补 `enable_testing()` + GoogleTest + CTest；补 `clang-format`；记录工具链/依赖版本到 `docs/runbooks/toolchain.md`。
5. 保持 `http_demo` 原样作为参考示例（或移到 `reference/http_demo/`），不在此基础上堆业务。
6. 验收：干净构建通过、`ctest` 至少 1 个测试通过、format 检查通过、`git status` 干净。

#### Phase 1 — 分层骨架与基础设施（计划原阶段）

1. `shared`：Result/Error/Status、分页游标类型、request_id。
2. `platform`：配置（文件+env+flag）、日志（脱敏）、时间（UTC）、随机数、优雅退出。
3. `platform/mysql`：Prepared Statement 封装 + 有界连接池 + 超时；**必须评估 bthread 友好性**（bRPC 自带 MySQL 客户端 vs libmysqlclient + 专用 executor；以官方文档/实测为准，不凭记忆假设）。
4. `platform/redis`：Cache 端口 + adapter；统一 key 前缀/TTL/失效策略；评估 hiredis 与 bRPC Redis 客户端。
5. `IObjectStorage` + `LocalFileStorage`：随机 key、路径校验、临时文件 + 原子 rename、失败清理。
6. migration 工具 + 基线 schema（可先空表/最小表）。
7. Composition Root；fake adapters；GTest 覆盖 Domain/Application 与 adapter 契约。
8. 验收：Domain/Application 可在无真实 MySQL/Redis/FS 的情况下测试；fake 可替换基础设施。
9. **前置**：MySQL 安装方式确认；GTest 获取方式确认。

#### Phase 2 — Identity

注册、登录、登出、`/me`、资料；安全密码哈希、随机 token、只存 token hash、登录限频；重复账号/错误密码/过期撤销/并发唯一约束测试。需先定密码哈希方案（OpenSSL scrypt/PBKDF2 vs libargon2/bcrypt；见 12.4）。

#### Phase 3 — Media（与 Nginx 一起）

上传校验（大小/扩展名/MIME/magic bytes）、随机对象 key、防路径穿越、原子落盘、失败清理、元数据、访问 URL、删除/引用检查；上传并发独立限额；**Nginx `/uploads/*` 直接服务图片**；补 systemd/Nginx 示例。验收：伪造图片/穿越被拒绝；失败无不可追踪文件；图片 GET 不经 bRPC。

#### Phase 4 — Note

发布、编辑、删除、详情、最新列表、用户笔记、多图关联；稳定游标分页（`(created_at, id)`）；权限；事务边界；与 Media 的关联一致性。验收：权限、分页稳定、图片关联完整。

#### Phase 5 — Interaction

评论、删除自己的评论、点赞/取消（幂等 + `(user_id,note_id)` 唯一约束）；计数以 MySQL 为准，Redis 仅缓存并有回源/修复策略。验收：并发重复点赞不产生重复关系；不能删他人评论；计数可核对。

#### Phase 6 — Vue 前端

Vue 3 + TS + Vite + Router + Pinia；登录注册、首页信息流、详情、发布、个人主页、评论点赞；API client、统一错误、上传进度、loading/empty/error；Vitest/E2E 基础测试；明确 token 存储策略（优先评估 HttpOnly Cookie；Bearer 必须评估 XSS）。**API 契约文档应在前端开工前冻结。**

#### Phase 7 — 性能、安全、稳定性

k6/wrk API + sysbench MySQL + 图片 GET/上传独立压测；监控 bRPC/DB pool/Redis/Nginx/磁盘/网络；100/300/500 QPS 验证；2–4 小时 soak；异机备份与恢复演练。安全项（限流、TLS、安全头、上传防护、日志脱敏）应在对应阶段提前落地，不要全部堆到最后。

### 10.3 依赖顺序（简图）

```text
Phase 0.5 基线
   └─> Phase 1 平台骨架（ports + adapters + migrations + composition root）
          └─> Phase 2 Identity
                 ├─> Phase 3 Media + Nginx
                 │      └─> Phase 4 Note
                 │             └─> Phase 5 Interaction
                 │                    └─> Phase 6 Vue（API 契约需提前冻结）
                 └────────────────────────> Phase 7 加固/压测/备份
```

关键点：

- **Identity 必须先于 Media/Note/Interaction**（认证上下文是横切依赖）。
- **Media 必须先于 Note**（先上传取得 `media_id`，再创建笔记关联）。
- **Note 必须先于 Interaction**（评论/点赞需要笔记存在性/可见性）。
- **Nginx 应与 Media 同期引入**，否则图片 GET 会错误地走 bRPC。
- **API 文档/错误信封应在 Phase 1 确定**，否则前端和所有模块会各自发明格式。
- **MySQL 安装是 Phase 1 的硬前置**；在解决前只能做 ports/fakes/纯单元测试。

---

## 11. Phase 0 验收对照

计划 Phase 0 要求：检查目录/CMake/proto/依赖/功能/git status；clean build 并记录版本；建立 clang-format、编译警告、CTest、GoogleTest、AGENTS/ADR；输出差距清单和最小重构步骤；验收 clean build + CTest 成功。

| 验收项 | 状态 | 说明 |
|---|---|---|
| 检查目录、CMake、proto、依赖版本、现有功能 | **已完成** | 见第 2–7 节 |
| 检查 git status | **无法完成** | 不是 Git 仓库（R1） |
| Ubuntu/Debian clean build | **已完成** | `/tmp` 独立构建两次，exit 0 |
| 记录 bRPC/Protobuf/OpenSSL/MySQL/Redis 版本 | **已完成** | 见 3.2；MySQL 未安装 |
| 建立 clang-format | **未完成** | 未安装，Phase 0 只读不安装 |
| 编译警告基线 | **已完成** | 4 条，均第三方头文件 |
| 建立 CTest | **未完成** | 无测试；`No tests were found!!!` |
| 建立 GoogleTest | **未完成** | 未安装 |
| AGENTS/ADR | **未完成** | 无相关文档；本报告可作 ADR 输入 |
| 输出差距清单和最小重构步骤 | **已完成** | 第 7、9、10 节 |
| 不覆盖用户改动 | **已完成** | 未修改任何现有文件；仅新增本报告 |
| 不做无关重构 | **已完成** | 只读审计 |

**判定：Phase 0 的“构建/运行基线”通过；“工程基线（VCS + 自动化测试 + 格式化 + 根目录）”未通过，需要 Phase 0.5 补齐。** 这不算失败，而是当前工作区实际情况决定的必要补充；在补齐前不建议进入 Phase 1 的业务/平台实现。

---

## 12. 待用户确认的决策（进入 Phase 1 前）

以下问题会改变后续实施方案，需用户选择；本审计不擅自引入或安装。

### 12.1 仓库根目录与迁移方式

- **方案 A（推荐，改动最小）**：以 `/home/land/lllttt/imagenote_phase1/` 为仓库根，`git init`；把 `CLAUDE.md`、`CLAUDE_CODE_PLAN.md` 复制/移动到根；`.gitignore` 排除 brpc 源码/build 和 `.deps`；新业务目录与 `http_demo/` 同级。
- **方案 B**：新建 `/home/land/lllttt/imagenote_phase1/imagenote/` 作为独立仓库根，规划文档移入；`env.sh`/brpc/.deps 留在父目录，通过环境变量或 `CMakeLists` 路径引用。
- **方案 C**：把当前 `imagenote_claude_code_plan/` 作为根，把代码放进来；需要把 `http_demo`、`env.sh`、构建环境全部迁入或重新指向。

请确认 A/B/C（或给出其他根路径）。**未确认前不移动任何文件。**

### 12.2 MySQL 的安装/运行方式

当前无 MySQL Server/客户端库、无 sudo、无 Docker。可行路径：

1. 用户提供 sudo 密码/权限，安装 `mysql-server` + `libmysqlclient-dev`（apt 候选 8.0.46）。
2. 沿用现有模式，从 Ubuntu deb **用户态解包** MySQL client 库（和现有 protobuf/gflags 一样），Server 可用用户态 `mysqld` + 独立 datadir 运行；需要验证可行性与许可。
3. 使用远程/已有 MySQL 实例（需要连接信息与网络可达）。
4. 先只做 ports/fake，MySQL 集成延后（不推荐拖到 Phase 2 之后）。

请确认方式；若选 1/2，还需确认 **MySQL 8.0.46 是否可接受**（计划参考的是 8.4）。

### 12.3 GoogleTest / clang-format 的获取方式

- 用户态解包 `libgtest-dev`（1.11）与 `clang-format`（14），与现有 `.deps` 模式一致（推荐，离线可复现）。
- CMake `FetchContent` 从网络拉取 GoogleTest（需要网络；版本需固定）。
- 用户提供 sudo 安装系统包。

请确认。没有 GTest 就无法满足“新用例需测试”和 Phase 0 的 CTest 验收。

### 12.4 密码哈希与 Token 方案（Phase 2 前置）

计划要求“密码只保存安全哈希；Token 高熵随机值，DB 只存 token hash”。可用基础：

- OpenSSL 3.0.2 已安装：`RAND_bytes`、`SHA-256`、`scrypt`/PBKDF2 可用。
- **Argon2id/bcrypt 库未安装**；若要求 Argon2id，需要新增依赖（需批准）。
- 推荐在 Phase 1 末尾确定：Argon2id（新增 libargon2）或 OpenSSL scrypt（无新增依赖，需合理参数与版本化格式）；Token 用 `RAND_bytes` 生成、SHA-256 存储。

请确认偏好；未确认前不引入密码哈希库。

### 12.5 Redis 客户端方案

- 方式 A：使用已安装的 `hiredis` 0.14.1（同步 API 需配独立线程/异步用法，避免阻塞 bthread）。
- 方式 B：评估 bRPC 自带 Redis 客户端（若满足 prepared/超时/连接池需求，可少一个依赖）。
- 方式 C：后续再引入其他客户端（需批准）。

建议 Phase 1 先做接口与 fake，选型以官方文档和最小压测为准；请确认是否允许评估 bRPC 内置客户端。

### 12.6 `http_demo` 的去留

- **推荐**：保留为 `reference/http_demo` 或原样保留，作为“bRPC 静态托管/路径穿越防护”的参考；**不把它扩展成业务网关**。
- 备选：把 `server.cpp` 的路由/静态能力重构成 `delivery/http` 的一部分（工作量更大，且会把 demo 的同步 IO 习惯带进来）。

请确认是否同意“保留 demo、另建 backend 骨架”。

### 12.7 其他需确认项

- 是否同意 Phase 0.5 先做（Git/C++17/CTest/GTest/format/根目录），再进入 Phase 1。
- 前端 Node 24 / Vue 工具链版本是否按官方当前稳定版选择（Phase 6 前确认）。
- 图片存储目录、Nginx 域名/证书、部署用户等运维参数（Phase 3/7 前确认）。

---

## 13. 审计结论

1. **当前工作区不是计划所假设的“有旧 starter 的仓库”，而是一个 brpc 构建环境 + `http_demo` 示例 + 规划文档。** 所有 ImageNote 业务能力均为 0%，必须按 greenfield 建设。
2. **可构建性已实测成立**：干净构建 exit 0，smoke 测试 PASS；C++17 预检通过。构建环境可用但不可移植，依赖用户态 deb 与 `LD_LIBRARY_PATH`。
3. **最大风险不是代码质量，而是工程基线缺失**：无 Git、无 CTest/GTest、无根目录约定、MySQL 未安装。这些问题会直接阻塞 Phase 1 的“可验收”要求。
4. **建议先执行 Phase 0.5（1–2 天）**：确定仓库根、初始化 Git + `.gitignore`、切 C++17、建 CTest/GTest/clang-format、记录工具链。然后严格按 Phase 1 → Identity → Media（含 Nginx）→ Note → Interaction → Vue → 加固 的顺序推进。
5. **在用户确认第 12 节的决策前，不进入 Phase 1，不修改代码，不安装新依赖。** 本阶段到此为止，等待确认。

---

## 附录 A：实际执行的命令与结果摘要

```bash
# 1) 仓库/版本控制
git status            # fatal: not a git repository
git log --oneline     # fatal: not a git repository

# 2) 干净构建（两次，均在 /tmp，未改动现有 build）
source /home/land/lllttt/imagenote_phase1/env.sh
cmake -S http_demo -B /tmp/imagenote_audit_build -G Ninja \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build /tmp/imagenote_audit_build -j"$(nproc)"
# => exit 0；0 error；4 warning（第三方 brpc/protobuf 头文件）

# 3) 现有 smoke 测试
cd http_demo && ./test_smoke.sh
# => PASS: static page, API, 404 and traversal checks（exit 0）

# 4) CTest
ctest --test-dir http_demo/build
# => No tests were found!!!

# 5) C++17 预检
g++ -std=c++17 -Wall -Wextra -Wno-unused-parameter \
    -I"$BRPC_INCLUDE" -I"$BRPC_DEPS/include" -I/tmp/imagenote_audit_build \
    -c http_demo/server.cpp -o /tmp/server17.o
# => exit 0；2 warning（brpc 头文件 deprecated）

# 6) 额外探测（临时实例，端口 18081）
curl /api/hello?name=Alice        # 200 JSON
curl -I /                         # 200，无 body
curl -X POST /api/hello           # 405
curl /status                      # 404（master service 屏蔽内置服务）
curl /escape（symlink -> /etc/passwd） # 403，无泄漏
curl --path-as-is /%2e%2e/etc/passwd   # 404，无泄漏
curl --path-as-is //etc/passwd         # 404，无泄漏

# 7) 环境检查
sudo -n true                       # a password is required
which docker podman                # 无
which mysqld mysql mysql_config    # 无
redis-cli ping                     # PONG
pkg-config --modversion hiredis    # 0.14.1
node --version && npm --version    # v24.14.1 / 11.11.0
```

## 附录 B：审计期间的新增/临时产物

- 新增：`/home/land/lllttt/imagenote_phase1/imagenote_claude_code_plan/PROJECT_AUDIT.md`（本报告）。
- 临时构建目录：`/tmp/imagenote_audit_build/`、`/tmp/audit_build2/`（不在仓库内，可删除）。
- 临时日志/对象：`/tmp/audit_build.log`、`/tmp/server17.log`、`/tmp/server17.o` 等。
- 未修改任何现有源码、脚本、配置、`http_demo/build/` 产物或 `public/` 内容；smoke 测试写入的 `public/__smoke_test.txt` 已由脚本清理（当前 `public/` 仅 `index.html`）。

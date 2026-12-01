# brpc HTTP 展示 Demo 设计

## 目标

在 `/home/land/lllttt/imagenote_phase1/http_demo/` 创建一个独立、可直接构建运行的 brpc HTTP 服务，
用于展示 `public/` 目录下的 HTML 前端页面，并提供一个简单的 JSON API 演示前后端交互。

## 范围

包含：

- 静态文件服务，默认根目录为 `public/`
- 首页 `GET /` 返回 `public/index.html`
- 演示 API `GET /api/hello?name=...` 返回 JSON
- 常用静态文件 MIME 类型
- 路径穿越防护
- 示例前端页面（HTML + 内联 CSS/JS）
- CMake 构建脚本和启动脚本
- 启动后的 curl 冒烟验证

不包含：

- 用户认证、HTTPS、压缩、缓存优化
- 目录列表、文件上传、范围请求
- 单元测试框架；使用命令行冒烟测试验证
- brpc 内置 `/status`、`/vars` 页面；接管全部 HTTP 请求后这些服务不在此端口暴露

## 目录结构

```text
http_demo/
├── CMakeLists.txt
├── server.cpp
├── build.sh
├── run.sh
├── README.md
└── public/
    └── index.html
```

## 服务设计

使用一个 proto service，包含 `default_method`。通过
`ServerOptions::http_master_service` 接管全部 HTTP 请求，这样 `/` 不会被
brpc 内置首页占用。`default_method` 内部根据请求路径分发：

- `/api/hello`：返回 JSON
- 其他路径：读取静态文件

服务参数：

- `--port`：监听端口，默认 `8080`
- `--root`：静态文件目录，默认 `public`
- `--idle_timeout_s`：连接空闲超时，默认 `-1`

响应规则：

- `GET /`：返回 `public/index.html`
- `GET /api/hello?name=Alice`：
  ```json
  { "message": "Hello, Alice!", "server_time": "2026-11-23 18:30:00" }
  ```
- 其他 GET：在 `public/` 下查找对应文件
- 文件不存在：返回 404
- 非 GET/HEAD 方法：返回 405
- 非法路径：返回 400/403

静态文件安全：

1. 只接受相对路径，拒绝 NUL 字符和包含 `..` 的路径段。
2. 使用 `realpath` 规范化根目录和目标路径。
3. 目标路径必须位于规范化后的根目录内，否则拒绝。
4. 目录请求自动尝试其下的 `index.html`。

## 前端设计

`public/index.html` 是一个自包含页面：

- 简洁的深色渐变背景和居中卡片
- 输入框用于填写名字
- 按钮调用 `/api/hello`
- 展示 API 返回的问候语和服务端时间
- 请求失败时显示错误信息
- 不依赖外部 CDN、字体或图片，离线可用

## 构建与运行

构建：

```bash
cd /home/land/lllttt/imagenote_phase1
source env.sh
cd http_demo
./build.sh
```

运行：

```bash
./run.sh
# 或
./build/http_demo --root=public --port=8080
```

访问：

```text
http://127.0.0.1:8080/
http://127.0.0.1:8080/api/hello?name=Alice
```

## 验证

实现完成后执行：

1. `./build.sh`，确认退出码为 0。
2. 启动服务，确认端口监听。
3. `curl /` 返回 HTML 且包含页面标题。
4. `curl /api/hello?name=Alice` 返回 JSON 和问候语。
5. 请求不存在路径返回 404。
6. 使用 `curl --path-as-is` 请求路径穿越，确认不会返回系统文件。
7. 停止服务，清理测试进程。

## 验收标准

- 构建成功并可启动。
- 首页可以直接作为普通 HTML 页面展示。
- 替换 `public/index.html` 或增加其他静态资源后无需改 C++ 代码。
- API 请求能从页面成功调用并显示结果。
- 路径穿越请求被拒绝。

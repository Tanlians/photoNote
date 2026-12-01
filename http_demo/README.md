# brpc HTTP Demo

一个使用 Apache bRPC 1.18.0 提供静态 HTML 页面和 JSON API 的最小示例。

服务通过 `ServerOptions::http_master_service` 接管全部 HTTP 请求，因此可以直接
把 `/` 映射到自己的前端页面，而不显示 brpc 默认首页。

## 构建与运行

```bash
cd /home/land/lllttt/imagenote_phase1
source env.sh
cd http_demo
./build.sh
./run.sh
```

浏览器访问 <http://127.0.0.1:8080/>。

自定义端口或静态目录：

```bash
PORT=9000 ./run.sh
ROOT=/path/to/your/frontend ./run.sh
```

也可以直接运行：

```bash
./build/http_demo --root=public --port=8080
```

## 路由

| 路径 | 行为 |
| --- | --- |
| `GET /` | 返回 `public/index.html` |
| `GET /api/hello?name=Alice` | 返回 JSON 问候语和服务端时间 |
| `GET <其他路径>` | 从 `public/` 返回对应静态文件 |
| 不存在路径 | 404 |
| 非 GET/HEAD | 405 |

示例 API 响应：

```json
{"message":"Hello, Alice!","server_time":"2026-11-24 11:55:00"}
```

## 替换前端

把自己的 HTML/CSS/JS 放进 `public/`，入口文件命名为 `index.html` 即可，
服务端代码不需要修改。静态文件支持 html、css、js、json、svg、png、jpg、
gif、ico、woff、woff2、ttf、wasm、pdf 等常见类型。

## 说明

- 因为 `http_master_service` 接管了所有 HTTP 请求，本 demo 不暴露 brpc 的
  `/status`、`/vars` 等内置服务。
- 静态文件会做路径穿越检查，不允许访问 `public/` 之外的路径。
- 如果以后需要同时保留 brpc 内置服务，可以通过 `ServerOptions::internal_port`
  在另一个端口暴露内置服务。

## 验证

```bash
./test_smoke.sh
```

测试会启动一个临时服务实例（端口 18080），验证首页、API、404 和路径穿越防护。

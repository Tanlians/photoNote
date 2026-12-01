# brpc 1.18.0 本地编译环境

当前机器没有免密 sudo，因此依赖没有安装到系统目录，而是从 Ubuntu 22.04 的
apt 包中提取到了工程内的用户目录。无需 root 权限。

## 目录

| 路径 | 内容 |
| --- | --- |
| `brpc-1.18.0/` | brpc 源码 |
| `.deps/root/` | 解压后的 apt 包 |
| `.deps/prefix/` | 用户本地依赖前缀（include/lib/bin 的符号链接） |
| `brpc-1.18.0/build/` | CMake/Ninja 构建目录 |
| `brpc-1.18.0/build/output/lib/` | `libbrpc.a`、`libbrpc.so` |
| `brpc-1.18.0/build/output/include/` | brpc 头文件 |
| `brpc-1.18.0/build/output/bin/` | rpc_view、rpc_press 等工具 |

已准备的依赖版本：

- protobuf / protoc 3.12.4
- gflags 2.2.2
- leveldb 1.23
- OpenSSL 3.0.2（系统已安装）

## 使用

先加载环境变量：

```bash
cd /home/land/lllttt/imagenote_phase1
source env.sh
```

重新编译 brpc：

```bash
./build_brpc.sh
# 或自定义并行度
JOBS=2 ./build_brpc.sh
```

构建产物：

```text
brpc-1.18.0/build/output/lib/libbrpc.a
brpc-1.18.0/build/output/lib/libbrpc.so
brpc-1.18.0/build/output/include/brpc/...
```

## 示例：编译并运行 echo

echo 示例已经用同一套依赖构建完成：

```bash
cd /home/land/lllttt/imagenote_phase1/brpc-1.18.0/example/echo_c++/build

# 终端 1
./echo_server

# 终端 2（默认会持续每秒发一次请求，Ctrl-C 结束）
./echo_client
```

服务启动后可访问 `http://127.0.0.1:8000/status`。
`echo_server` 默认监听 8000 端口。

如果需要从头重建该示例：

```bash
cd /home/land/lllttt/imagenote_phase1
source env.sh
cd brpc-1.18.0/example/echo_c++
rm -rf build
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$BRPC_DEPS" \
  -DCMAKE_INCLUDE_PATH="$BRPC_DEPS/include" \
  -DCMAKE_LIBRARY_PATH="$BRPC_DEPS/lib" \
  -DCMAKE_PROGRAM_PATH="$BRPC_DEPS/bin"
cmake --build build -j"$(nproc)"
```

## 说明

- 当前构建为 `RelWithDebInfo`，同时生成静态库和共享库。
- 单元测试默认关闭（`BUILD_UNIT_TESTS=OFF`）。
- 运行依赖用户本地库的程序时，需要先 `source env.sh`，或者给可执行文件设置
  `RPATH` / `LD_LIBRARY_PATH`。
- 若以后拿到 sudo 权限，也可以改用系统包：
  ```bash
  sudo apt-get install -y libssl-dev libgflags-dev libprotobuf-dev \
    libprotoc-dev protobuf-compiler libleveldb-dev
  ```
  然后清空 `brpc-1.18.0/build/CMakeCache.txt` 重新配置即可。

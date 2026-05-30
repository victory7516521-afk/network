# MiniHttpd — 轻量级 HTTP 服务器设计文档

## 概述

一个支持静态文件服务和 CGI 的 HTTP/1.1 服务器，使用 C 语言 + pthread 实现。
面向 Linux 研发/嵌入式岗位面试作品，展示系统编程和网络协议能力。

## 项目结构

```
http-server/
├── src/
│   ├── main.c              # 入口，解析命令行参数
│   ├── server.c            # 网络层：socket/bind/listen/accept/线程管理
│   ├── server.h            # server 模块接口
│   ├── http_parser.c       # HTTP 请求解析（请求行、请求头）
│   ├── http_parser.h       # http_request_t 结构体定义
│   ├── http_response.c     # HTTP 响应构建（200/404/500）
│   ├── http_response.h     # response 模块接口
│   ├── static_handler.c    # 静态文件服务
│   ├── static_handler.h    # static_handler 接口
│   ├── cgi_handler.c       # CGI 执行
│   ├── cgi_handler.h       # cgi_handler 接口
│   └── utils.c             # 工具函数（Content-Type 映射等）
├── www/                    # 文档根目录（静态文件）
│   └── index.html
├── cgi-bin/                # CGI 程序目录
│   └── hello.cgi
├── Makefile
└── README.md
```

## 整体架构

```
main.c → 解析配置 → server_start(&cfg)
                         │
                    while(1):
                      accept()
                      → pthread_create(connection_handler, &client_fd)
                      → pthread_detach()
                              │
                     ┌────────┴────────┐
                     │ connection_handler (每线程)
                     │ do {
                     │   parse_http_request()  ← 读并解析 HTTP 请求
                     │   ╔═══════════════════════╗
                     │   ║  路径以 /cgi-bin/ 开头? ║
                     │   ╚═══════════════════════╝
                     │   ├─ 是 → serve_cgi()
                     │   └─ 否 → serve_static_file()
                     │   } while (keep_alive)
                     │   close(client_fd)
                     └────────────────────────
```

## 详细设计

### 1. server.c — 网络层

**数据结构：**
```c
typedef struct {
    int port;               // 监听端口（默认 8080）
    const char *doc_root;   // 文档根目录（默认 ./www）
    const char *cgi_dir;    // CGI 目录（默认 ./cgi-bin）
} server_config_t;
```

**接口：**
```c
int server_start(server_config_t *cfg);  // 启动服务器，循环 accept
```

**行为：**
- socket(AF_INET, SOCK_STREAM, 0) 创建 TCP 套接字
- setsockopt(SO_REUSEADDR) 允许快速重启
- bind() 绑定端口
- listen(backlog=128)
- while(1) 循环 accept()，每接到一个连接就创建线程
- 线程分离（pthread_detach），自动回收资源

### 2. http_parser.c — HTTP 请求解析

**数据结构：**
```c
typedef struct {
    char method[16];            // GET / POST
    char path[1024];            // /index.html
    char query_string[1024];    // ?name=value 部分
    char version[16];           // HTTP/1.1
    int  keep_alive;            // 0 = close, 1 = keep-alive
    int  body_length;           // POST 时 Content-Length 的值
} http_request_t;
```

**接口：**
```c
int parse_http_request(int client_fd, http_request_t *req);
// 返回: 0=成功, -1=解析失败或连接断开
```

**行为：**
- 逐字节读取，直到读到 `\r\n\r\n`（请求头结束标志）
- 第一行解析请求行：`GET /path?query HTTP/1.1`
- 后续行解析请求头，识别 `Connection: keep-alive/close`
- HTTP/1.1 默认 keep_alive = 1
- HTTP/1.0 默认 keep_alive = 0
- POST 请求时解析 Content-Length

### 3. connection_handler — 连接处理线程

服务器配置（server_config_t）作为全局变量，所有线程可见。

**伪代码：**
```c
void *connection_handler(void *arg) {
    int client_fd = (int)arg;

    do {
        http_request_t req;
        memset(&req, 0, sizeof(req));

        if (parse_http_request(client_fd, &req) != 0)
            break;  // 解析失败或客户端断开

        // 判断是否 CGI 请求
        if (strncmp(req.path, "/cgi-bin/", 9) == 0)
            serve_cgi(client_fd, &req, g_config.cgi_dir);
        else
            serve_static_file(client_fd, &req, g_config.doc_root);

    } while (req.keep_alive);

    close(client_fd);
    return NULL;
}
```

**关于 keep-alive 空闲超时：** v1 不做空闲超时，客户端长时间不发请求会导致线程一直阻塞在 recv。
这在面试中是一个可以聊的优化点（加 setsockopt SO_RCVTIMEO），不是缺陷。

### 4. static_handler.c — 静态文件服务

**接口：**
```c
int serve_static_file(int client_fd, http_request_t *req, const char *doc_root);
// 返回: 0=成功, -1=文件不存在（调用方负责 404）
```

**行为：**
- 拼接路径：`doc_root + req->path`
- 路径安全检查：拒绝包含 `..` 的路径，用 realpath 验证在 doc_root 下
- stat() 检查文件是否存在
- 根据扩展名映射 Content-Type
- 读取文件内容（用 read + 循环，支持大文件）
- 构造并发送 HTTP 响应

**Content-Type 映射表：**
| 扩展名 | Content-Type |
|--------|-------------|
| .html/.htm | text/html |
| .css | text/css |
| .js | text/javascript |
| .png | image/png |
| .jpg/.jpeg | image/jpeg |
| .gif | image/gif |
| .json | application/json |
| .txt | text/plain |
| .svg | image/svg+xml |
| 其他 | application/octet-stream |

### 5. cgi_handler.c — CGI 执行

**接口：**
```c
int serve_cgi(int client_fd, http_request_t *req, const char *cgi_dir);
// 返回: 0=成功, -1=失败
```

**行为：**
- 拼接 CGI 程序路径：`cgi_dir + req->path[8]`（跳过 `/cgi-bin/`）
- access(X_OK) 检查文件是否存在且可执行
- fork() 创建子进程
- 子进程设置环境变量后 exec，父进程 waitpid 等待
- dup2 将子进程的 stdout 重定向到 client_fd

**方法支持：** v1 只支持 GET 方法（CGI 和静态文件都适用）。
POST 支持留待后续扩展，CGI 的 POST 需要将请求体从 client_fd 读出来后，
通过管道传给子进程的 stdin，实现较复杂。

**CGI 环境变量：**
| 变量 | 值 |
|------|-----|
| SERVER_SOFTWARE | "MiniHttpd/1.0" |
| SERVER_PROTOCOL | "HTTP/1.1" |
| REQUEST_METHOD | GET / POST |
| QUERY_STRING | URL 中 ? 后面的部分 |
| SCRIPT_NAME | CGI 程序路径 |
| CONTENT_TYPE | POST 时的 Content-Type |
| CONTENT_LENGTH | POST 时的 body 长度 |

### 6. http_response.c — 响应构建

**接口：**
```c
void send_response_ok(int client_fd, const char *content_type,
                      const char *body, size_t body_len);
void send_response_404(int client_fd);
void send_response_500(int client_fd);
void send_response_400(int client_fd);
```

所有响应自动包含：状态行、Content-Type、Content-Length、Connection、Server、空行。

### 7. 错误处理策略

| 场景 | 处理方式 | Keep-alive? |
|------|---------|-------------|
| accept 失败 | perror + continue（不退出服务器） | — |
| 线程创建失败 | close 客户端连接 + continue | — |
| 请求解析失败 | send 400 + break（断开连接） | 断开 |
| 文件不存在 | send 404 + 根据 keep_alive 决定是否继续 | 遵循 |
| CGI fork/exec 失败 | send 500 + break（断开连接） | 断开 |
| send/recv 失败 | break（线程退出） | — |

### 8. 路径穿越防护

```c
// 检查路径中是否包含 ".."
if (strstr(req->path, "..")) {
    send_response_400(client_fd);
    return -1;
}

// 使用 realpath 规范化路径
char real_path[PATH_MAX];
char real_doc_root[PATH_MAX];
realpath(full_path, real_path);
realpath(doc_root, real_doc_root);

// 确认规范化后的路径在 doc_root 下
if (strncmp(real_path, real_doc_root, strlen(real_doc_root)) != 0) {
    send_response_404(client_fd);
    return -1;
}
```

## 测试方案

### 功能测试
```bash
# 静态文件
curl http://localhost:8080/index.html

# 404
curl http://localhost:8080/nonexist.html

# CGI
curl http://localhost:8080/cgi-bin/hello.cgi

# CGI 带参数
curl "http://localhost:8080/cgi-bin/hello.cgi?name=world"

# HTTP/1.0 连接
curl --http1.0 http://localhost:8080/index.html

# 路径穿越攻击（应返回 400 或 404）
curl http://localhost:8080/../../../etc/passwd
```

### 性能测试（可选）
```bash
ab -n 1000 -c 10 http://localhost:8080/index.html
```

## 文件清单与预估行数

| 文件 | 预估行数 | 职责 |
|------|---------|------|
| src/main.c | ~30 | 入口、配置 |
| src/server.c | ~80 | 网络层 |
| src/server.h | ~15 | 接口声明 |
| src/http_parser.c | ~150 | HTTP 解析 |
| src/http_parser.h | ~30 | 结构体 + 接口 |
| src/http_response.c | ~100 | 响应构建 |
| src/http_response.h | ~20 | 接口声明 |
| src/static_handler.c | ~120 | 静态文件 |
| src/static_handler.h | ~15 | 接口声明 |
| src/cgi_handler.c | ~100 | CGI 执行 |
| src/cgi_handler.h | ~15 | 接口声明 |
| src/utils.c | ~60 | 工具函数 |
| Makefile | ~15 | 构建 |
| www/index.html | ~20 | 测试用首页 |
| cgi-bin/hello.cgi | ~10 | 测试用 CGI |
| README.md | ~80 | 文档 |
| **总计** | **~850** | |

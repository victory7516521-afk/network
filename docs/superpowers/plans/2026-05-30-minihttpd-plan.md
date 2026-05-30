# MiniHttpd Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a complete HTTP/1.1 server with static file serving and CGI support, structured as a professional C project for GitHub portfolio.

**Architecture:** Multi-threaded (pthread per connection), blocking I/O, connection thread loops reading multiple requests while keep-alive. Four-layer split: network layer (server.c) → protocol layer (http_parser/response) → handler layer (static_handler/cgi_handler) → entry (main.c).

**Tech Stack:** C (C99), pthread, POSIX sockets, standard CGI (fork+exec).

**Project Root:** `e:/3-Linux程序/9-网络编程/code/http-server/`

---

### Task 1: Create project skeleton (directories, Makefile, test assets)

**Files:**
- Create: `http-server/Makefile`
- Create: `http-server/www/index.html`
- Create: `http-server/cgi-bin/hello.cgi`
- Create: `http-server/src/.gitkeep`

- [ ] **Step 1: Create directory structure**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
mkdir -p http-server/src http-server/www http-server/cgi-bin
```

- [ ] **Step 2: Write Makefile**

Write to `http-server/Makefile`:

```makefile
CC      = gcc
CFLAGS  = -Wall -Wextra -pthread -O2 -I src
LDFLAGS = -pthread
TARGET  = minihttpd

SRCS = src/main.c src/server.c src/http_parser.c \
       src/http_response.c src/static_handler.c src/cgi_handler.c src/utils.c
OBJS = $(SRCS:.c=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(TARGET) src/*.o
```

- [ ] **Step 3: Write test index.html**

Write to `http-server/www/index.html`:

```html
<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <title>MiniHttpd</title>
    <style>
        body { font-family: sans-serif; max-width: 600px; margin: 40px auto; text-align: center; }
        h1 { color: #2e7d32; }
        .info { background: #f5f5f5; padding: 20px; border-radius: 8px; }
    </style>
</head>
<body>
    <h1>✅ MiniHttpd 运行成功!</h1>
    <div class="info">
        <p>这是一个轻量级 HTTP/1.1 服务器</p>
        <p>支持静态文件服务和 CGI</p>
    </div>
</body>
</html>
```

- [ ] **Step 4: Write test CGI script**

Write to `http-server/cgi-bin/hello.cgi`:

```bash
#!/bin/bash
echo "Content-Type: text/html"
echo ""
echo "<html><body>"
echo "<h1>CGI Hello!</h1>"
echo "<p>请求方法: $REQUEST_METHOD</p>"
echo "<p>查询参数: $QUERY_STRING</p>"
echo "<p>脚本路径: $SCRIPT_NAME</p>"
echo "<p>服务器: $SERVER_SOFTWARE</p>"
echo "</body></html>"
```

Make it executable:

```bash
chmod +x http-server/cgi-bin/hello.cgi
```

- [ ] **Step 5: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/
git commit -m "init: project skeleton with Makefile and test assets"
```

---

### Task 2: server.h + server.c — 网络层

**Files:**
- Create: `http-server/src/server.h`
- Create: `http-server/src/server.c`

- [ ] **Step 1: Write server.h**

Write to `http-server/src/server.h`:

```c
#ifndef SERVER_H
#define SERVER_H

/* 服务器配置结构体 */
typedef struct {
    int port;             /* 监听端口（默认 8080） */
    const char *doc_root; /* 文档根目录（默认 ./www） */
    const char *cgi_dir;  /* CGI 目录（默认 ./cgi-bin） */
} server_config_t;

/* 全局配置，所有线程可访问 */
extern server_config_t g_config;

/* 启动服务器：socket → bind → listen → accept 循环 */
int server_start(void);

#endif /* SERVER_H */
```

- [ ] **Step 2: Write server.c**

Write to `http-server/src/server.c`:

```c
#include "server.h"
#include "http_parser.h"
#include "static_handler.h"
#include "cgi_handler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>

server_config_t g_config;

static void *connection_handler(void *arg) {
    int client_fd = (int)(long)arg;

    do {
        http_request_t req;
        memset(&req, 0, sizeof(req));

        /* 解析 HTTP 请求，失败则断开 */
        if (parse_http_request(client_fd, &req) != 0)
            break;

        /* 根据路径分发：/cgi-bin/ 开头走 CGI，其余走静态文件 */
        int ret;
        if (strncmp(req.path, "/cgi-bin/", 9) == 0)
            ret = serve_cgi(client_fd, &req, g_config.cgi_dir);
        else
            ret = serve_static_file(client_fd, &req, g_config.doc_root);

        /* 处理函数返回 -1 表示致命错误，断开连接 */
        if (ret != 0)
            break;

    } while (req.keep_alive);

    close(client_fd);
    return NULL;
}

int server_start(void) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) { perror("socket"); return -1; }

    /* SO_REUSEADDR: 服务器重启时不会 Address already in use */
    int opt = 1;
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(g_config.port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); close(sockfd); return -1;
    }

    if (listen(sockfd, 128) < 0) {
        perror("listen"); close(sockfd); return -1;
    }

    printf("MiniHttpd 启动: http://localhost:%d\n", g_config.port);
    printf("文档根目录: %s\n", g_config.doc_root);
    printf("CGI 目录: %s\n\n", g_config.cgi_dir);

    while (1) {
        struct sockaddr_in caddr;
        socklen_t len = sizeof(caddr);
        int client_fd = accept(sockfd, (struct sockaddr *)&caddr, &len);
        if (client_fd < 0) {
            perror("accept");
            continue;
        }

        printf("[连接] %s:%d\n",
               inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port));

        pthread_t tid;
        if (pthread_create(&tid, NULL, connection_handler,
                           (void *)(long)client_fd) != 0) {
            perror("pthread_create");
            close(client_fd);
            continue;
        }
        pthread_detach(tid);
    }

    close(sockfd);
    return 0;
}
```

- [ ] **Step 3: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/server.h http-server/src/server.c
git commit -m "feat: network layer with multi-thread accept loop"
```

---

### Task 3: http_parser.h + http_parser.c — HTTP 请求解析

**Files:**
- Create: `http-server/src/http_parser.h`
- Create: `http-server/src/http_parser.c`

- [ ] **Step 1: Write http_parser.h**

Write to `http-server/src/http_parser.h`:

```c
#ifndef HTTP_PARSER_H
#define HTTP_PARSER_H

/* HTTP 请求解析结果 */
typedef struct {
    char method[16];         /* GET / POST */
    char path[1024];         /* /index.html */
    char query_string[1024]; /* ?name=value 部分 */
    int  keep_alive;         /* 0=close, 1=keep-alive */
} http_request_t;

/*
 * 从 client_fd 读取并解析一个 HTTP 请求
 * 返回: 0=成功, -1=解析失败或连接断开
 */
int parse_http_request(int client_fd, http_request_t *req);

#endif /* HTTP_PARSER_H */
```

- [ ] **Step 2: Write http_parser.c**

Write to `http-server/src/http_parser.c`:

```c
#include "http_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/socket.h>

/*
 * 从 socket 逐字节读取一行（以 \n 结尾）。
 * 这是最安全的方式——不会多读属于下一个请求的数据，
 * 对 keep-alive 多请求处理至关重要。
 */
static int read_line(int fd, char *buf, int maxlen) {
    int i = 0;
    char c;
    while (i < maxlen - 1) {
        if (recv(fd, &c, 1, 0) <= 0)
            return -1;
        buf[i++] = c;
        if (c == '\n')
            break;
    }
    buf[i] = '\0';
    return i;
}

/* 去掉字符串末尾的 \r\n（如果有的话） */
static void trim_crlf(char *s) {
    int len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n'))
        s[--len] = '\0';
}

int parse_http_request(int client_fd, http_request_t *req) {
    char line[4096];

    /* ========== 1. 读请求行 ========== */
    /* 格式: GET /path?query HTTP/1.1\r\n */
    if (read_line(client_fd, line, sizeof(line)) <= 0)
        return -1;
    trim_crlf(line);

    char method[16], path[1024], version[16];
    if (sscanf(line, "%15s %1023s %15s", method, path, version) != 3)
        return -1;

    strncpy(req->method, method, sizeof(req->method) - 1);

    /* 分离 path 和 query_string */
    char *qmark = strchr(path, '?');
    if (qmark) {
        *qmark = '\0';
        strncpy(req->path, path, sizeof(req->path) - 1);
        strncpy(req->query_string, qmark + 1, sizeof(req->query_string) - 1);
    } else {
        strncpy(req->path, path, sizeof(req->path) - 1);
        req->query_string[0] = '\0';
    }

    /* ========== 2. 确定 keep-alive 默认值 ========== */
    /* HTTP/1.1 默认 keep-alive，HTTP/1.0 默认 close */
    if (strcmp(version, "HTTP/1.1") == 0)
        req->keep_alive = 1;
    else
        req->keep_alive = 0;

    /* ========== 3. 读请求头 ========== */
    while (1) {
        if (read_line(client_fd, line, sizeof(line)) <= 0)
            return -1;
        trim_crlf(line);

        /* 空行表示请求头结束 */
        if (line[0] == '\0')
            break;

        /* 解析 Connection 头部，覆盖默认值 */
        if (strncasecmp(line, "Connection:", 11) == 0) {
            const char *val = line + 11;
            while (*val == ' ') val++;
            if (strcasecmp(val, "close") == 0)
                req->keep_alive = 0;
            else if (strcasecmp(val, "keep-alive") == 0)
                req->keep_alive = 1;
        }
    }

    return 0;
}
```

- [ ] **Step 3: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/http_parser.h http-server/src/http_parser.c
git commit -m "feat: HTTP request parser with keep-alive support"
```

---

### Task 4: http_response.h + http_response.c — 响应构建

**Files:**
- Create: `http-server/src/http_response.h`
- Create: `http-server/src/http_response.c`

- [ ] **Step 1: Write http_response.h**

Write to `http-server/src/http_response.h`:

```c
#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H

#include <stddef.h>

void send_response_ok(int client_fd, const char *content_type,
                      const char *body, size_t body_len);
void send_response_404(int client_fd);
void send_response_500(int client_fd);
void send_response_400(int client_fd);

#endif /* HTTP_RESPONSE_H */
```

- [ ] **Step 2: Write http_response.c**

Write to `http-server/src/http_response.c`:

```c
#include "http_response.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

/* 通用响应发送函数，所有响应都经过这里 */
static void send_full_response(int client_fd, int status_code,
                                const char *status_text,
                                const char *content_type,
                                const char *body, size_t body_len) {
    char header[512];
    int n = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: keep-alive\r\n"
        "Server: MiniHttpd/1.0\r\n"
        "\r\n",
        status_code, status_text, content_type, body_len);

    send(client_fd, header, n, 0);
    if (body && body_len > 0)
        send(client_fd, body, body_len, 0);
}

void send_response_ok(int client_fd, const char *content_type,
                      const char *body, size_t body_len) {
    send_full_response(client_fd, 200, "OK",
                       content_type, body, body_len);
}

void send_response_404(int client_fd) {
    const char *body = "<html><body><h1>404 Not Found</h1></body></html>";
    send_full_response(client_fd, 404, "Not Found",
                       "text/html", body, strlen(body));
}

void send_response_500(int client_fd) {
    const char *body = "<html><body><h1>500 Internal Server Error</h1></body></html>";
    send_full_response(client_fd, 500, "Internal Server Error",
                       "text/html", body, strlen(body));
}

void send_response_400(int client_fd) {
    const char *body = "<html><body><h1>400 Bad Request</h1></body></html>";
    send_full_response(client_fd, 400, "Bad Request",
                       "text/html", body, strlen(body));
}
```

- [ ] **Step 3: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/http_response.h http-server/src/http_response.c
git commit -m "feat: HTTP response builder (200/404/500/400)"
```

---

### Task 5: utils.c — 工具函数

**Files:**
- Create: `http-server/src/utils.h`
- Create: `http-server/src/utils.c`

- [ ] **Step 1: Write utils.h**

Write to `http-server/src/utils.h`:

```c
#ifndef UTILS_H
#define UTILS_H

/* 根据文件扩展名返回 Content-Type 字符串 */
const char *get_content_type(const char *path);

#endif /* UTILS_H */
```

- [ ] **Step 2: Write utils.c**

Write to `http-server/src/utils.c`:

```c
#include "utils.h"
#include <string.h>

const char *get_content_type(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";

    if (strcmp(ext, ".html") == 0 || strcmp(ext, ".htm") == 0)
        return "text/html";
    if (strcmp(ext, ".css") == 0)
        return "text/css";
    if (strcmp(ext, ".js") == 0)
        return "text/javascript";
    if (strcmp(ext, ".png") == 0)
        return "image/png";
    if (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".jpeg") == 0)
        return "image/jpeg";
    if (strcmp(ext, ".gif") == 0)
        return "image/gif";
    if (strcmp(ext, ".json") == 0)
        return "application/json";
    if (strcmp(ext, ".txt") == 0)
        return "text/plain";
    if (strcmp(ext, ".svg") == 0)
        return "image/svg+xml";

    return "application/octet-stream";
}
```

- [ ] **Step 3: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/utils.h http-server/src/utils.c
git commit -m "feat: utility functions (Content-Type mapping)"
```

---

### Task 6: static_handler.h + static_handler.c — 静态文件服务

**Files:**
- Create: `http-server/src/static_handler.h`
- Create: `http-server/src/static_handler.c`

- [ ] **Step 1: Write static_handler.h**

Write to `http-server/src/static_handler.h`:

```c
#ifndef STATIC_HANDLER_H
#define STATIC_HANDLER_H

#include "http_parser.h"

/*
 * 处理静态文件请求
 * 返回: 0=正常（已发送响应，可能是 404），-1=致命错误(连接断开)
 */
int serve_static_file(int client_fd, http_request_t *req,
                      const char *doc_root);

#endif /* STATIC_HANDLER_H */
```

- [ ] **Step 2: Write static_handler.c**

Write to `http-server/src/static_handler.c`:

```c
#include "static_handler.h"
#include "http_response.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <limits.h>
#include <stdlib.h>

int serve_static_file(int client_fd, http_request_t *req,
                      const char *doc_root) {
    /* ========== 1. 路径穿越防护 ========== */
    if (strstr(req->path, "..") != NULL) {
        send_response_400(client_fd);
        return 0;
    }

    /* ========== 2. 拼接完整路径 ========== */
    char full_path[PATH_MAX];
    snprintf(full_path, sizeof(full_path), "%s%s", doc_root, req->path);

    /* 如果路径以 / 结尾，自动补 index.html */
    size_t len = strlen(full_path);
    if (full_path[len - 1] == '/')
        strncat(full_path, "index.html", sizeof(full_path) - len - 1);

    /* ========== 3. 检查文件是否存在 ========== */
    struct stat st;
    if (stat(full_path, &st) != 0 || !S_ISREG(st.st_mode)) {
        send_response_404(client_fd);
        return 0;
    }

    /* ========== 4. 打开并发送文件 ========== */
    int fd = open(full_path, O_RDONLY);
    if (fd < 0) {
        send_response_404(client_fd);
        return 0;
    }

    /* 先发响应头 */
    const char *content_type = get_content_type(full_path);
    char header[256];
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "Connection: keep-alive\r\n"
        "Server: MiniHttpd/1.0\r\n"
        "\r\n",
        content_type, (long)st.st_size);
    send(client_fd, header, header_len, 0);

    /* 用 read + send 循环发送文件内容，避免大文件一次性分配内存 */
    char buf[8192];
    int n;
    while ((n = read(fd, buf, sizeof(buf))) > 0) {
        int remain = n;
        char *ptr = buf;
        while (remain > 0) {
            int sent = send(client_fd, ptr, remain, 0);
            if (sent < 0) { close(fd); return -1; }
            remain -= sent;
            ptr += sent;
        }
    }

    close(fd);
    return 0;
}
```

- [ ] **Step 3: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/static_handler.h http-server/src/static_handler.c
git commit -m "feat: static file serving with path traversal protection"
```

---

### Task 7: cgi_handler.h + cgi_handler.c — CGI 执行

**Files:**
- Create: `http-server/src/cgi_handler.h`
- Create: `http-server/src/cgi_handler.c`

- [ ] **Step 1: Write cgi_handler.h**

Write to `http-server/src/cgi_handler.h`:

```c
#ifndef CGI_HANDLER_H
#define CGI_HANDLER_H

#include "http_parser.h"

/*
 * 处理 CGI 请求
 * 返回: 0=正常, -1=致命错误（连接断开）
 */
int serve_cgi(int client_fd, http_request_t *req, const char *cgi_dir);

#endif /* CGI_HANDLER_H */
```

- [ ] **Step 2: Write cgi_handler.c**

Write to `http-server/src/cgi_handler.c`:

```c
#include "cgi_handler.h"
#include "http_response.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <limits.h>

int serve_cgi(int client_fd, http_request_t *req, const char *cgi_dir) {
    /* ========== 1. 提取脚本路径 ========== */
    /* req->path = "/cgi-bin/hello.cgi"，跳过 9 个字符得 "hello.cgi" */
    const char *script_name = req->path + 9;

    /* 防止只有 /cgi-bin/ 没有脚本名的情况 */
    if (script_name[0] == '\0') {
        send_response_404(client_fd);
        return 0;
    }

    /* ========== 2. 拼接 CGI 程序完整路径 ========== */
    char script_path[PATH_MAX];
    snprintf(script_path, sizeof(script_path), "%s/%s", cgi_dir, script_name);

    /* ========== 3. 检查文件是否存在且可执行 ========== */
    struct stat st;
    if (stat(script_path, &st) != 0 || access(script_path, X_OK) != 0) {
        send_response_404(client_fd);
        return 0;
    }

    /* ========== 4. fork 执行 CGI 程序 ========== */
    pid_t pid = fork();
    if (pid < 0) {
        /* fork 失败，返回 500 并断开连接 */
        send_response_500(client_fd);
        return -1;
    }

    if (pid == 0) {
        /* ---- 子进程 ---- */
        /* 设置 CGI 环境变量 */
        setenv("SERVER_SOFTWARE", "MiniHttpd/1.0", 1);
        setenv("SERVER_PROTOCOL", "HTTP/1.1", 1);
        setenv("REQUEST_METHOD", "GET", 1);
        setenv("QUERY_STRING", req->query_string, 1);
        setenv("SCRIPT_NAME", req->path, 1);

        /* stdout → client_fd: CGI 程序写 stdout 就是给客户端发响应 */
        dup2(client_fd, STDOUT_FILENO);
        close(client_fd);

        /* 执行 CGI 程序 */
        execl(script_path, script_path, NULL);

        /* execl 失败才会走到这里 */
        _exit(1);
    }

    /* ---- 父进程: 等待 CGI 程序结束 ---- */
    waitpid(pid, NULL, 0);
    return 0;
}
```

- [ ] **Step 3: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/cgi_handler.h http-server/src/cgi_handler.c
git commit -m "feat: CGI handler with fork+exec"
```

---

### Task 8: main.c — 入口 + 参数解析

**Files:**
- Create: `http-server/src/main.c`

- [ ] **Step 1: Write main.c**

Write to `http-server/src/main.c`:

```c
#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

/* Ctrl+C 时优雅退出 */
static volatile int running = 1;
static void handle_signal(int sig) {
    (void)sig;
    running = 0;
    printf("\n正在关闭服务器...\n");
    exit(0);
}

int main(int argc, char *argv[]) {
    /* 默认配置 */
    g_config.port     = 8080;
    g_config.doc_root = "./www";
    g_config.cgi_dir  = "./cgi-bin";

    /* 解析命令行参数: -p 端口 -d 文档根目录 */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0 && i + 1 < argc)
            g_config.port = atoi(argv[++i]);
        else if (strcmp(argv[i], "-d") == 0 && i + 1 < argc)
            g_config.doc_root = argv[++i];
        else if (strcmp(argv[i], "-h") == 0) {
            printf("用法: %s [-p 端口] [-d 文档目录]\n", argv[0]);
            return 0;
        }
    }

    /* 注册信号处理，Ctrl+C 时退出 */
    signal(SIGINT, handle_signal);

    /* 启动服务器 */
    return server_start();
}
```

- [ ] **Step 2: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/src/main.c
git commit -m "feat: entry point with command-line argument parsing"
```

---

### Task 9: 编译 + 快速冒烟测试

- [ ] **Step 1: 编译**

```bash
cd "e:/3-Linux程序/9-网络编程/code/http-server"
make clean && make
```

Expected output: no errors or warnings, `minihttpd` binary is produced.

```
MiniHttpd build completed. Run: ./minihttpd -p 8080
```

- [ ] **Step 2: 启动服务器（后台）**

```bash
cd "e:/3-Linux程序/9-网络编程/code/http-server"
./minihttpd -p 8080 &
sleep 1
```

- [ ] **Step 3: 测试静态文件**

```bash
curl -v http://localhost:8080/index.html
```

Expected: HTTP/1.1 200 OK, Content-Type: text/html, 返回 HTML 页面内容。

- [ ] **Step 4: 测试 404**

```bash
curl -v http://localhost:8080/nonexist.html
```

Expected: HTTP/1.1 404 Not Found

- [ ] **Step 5: 测试 CGI**

```bash
curl -v http://localhost:8080/cgi-bin/hello.cgi
```

Expected: CGI 脚本输出的 HTML 内容，包含 REQUEST_METHOD=GET 等信息。

- [ ] **Step 6: 测试 CGI 带参数**

```bash
curl -v "http://localhost:8080/cgi-bin/hello.cgi?name=test&lang=C"
```

Expected: QUERY_STRING 显示为 "name=test&lang=C"

- [ ] **Step 7: 测试路径穿越防护**

```bash
curl -v http://localhost:8080/../../../etc/passwd
```

Expected: 400 Bad Request

- [ ] **Step 8: 测试 HTTP/1.0（keep-alive 应被禁用）**

```bash
curl --http1.0 -v http://localhost:8080/index.html
```

Expected: 返回 200 OK，连接在响应后关闭

- [ ] **Step 9: 停止服务器**

```bash
kill %1 2>/dev/null; wait 2>/dev/null
```

- [ ] **Step 10: 提交修复（如果有）**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add -A
git commit -m "fix: build and test fixes"
```

---

### Task 10: README.md — 项目文档

**Files:**
- Create: `http-server/README.md`

- [ ] **Step 1: Write README.md**

Write to `http-server/README.md`:

```markdown
# MiniHttpd — 轻量级 HTTP/1.1 服务器

用 C 语言从零实现的 HTTP/1.1 服务器，支持静态文件服务和 CGI 动态内容。
作为 Linux 网络编程的学习项目，展示了完整的系统编程实践。

## 功能

- [x] HTTP/1.1 长连接（keep-alive），单连接可处理多个请求
- [x] 静态文件服务，自动识别 Content-Type
- [x] CGI 支持（bash、Python、C 等任意可执行程序）
- [x] 多线程并发（pthread，每连接一线程）
- [x] 路径穿越防护
- [x] 完整的错误页面（400/404/500）
- [ ] HTTPS 支持（待后续扩展）
- [ ] epoll 多路复用（待后续扩展）

## 快速开始

```bash
make
./minihttpd -p 8080 -d ./www
```

然后打开 http://localhost:8080

### 测试静态文件

```bash
curl http://localhost:8080/index.html
curl http://localhost:8080/nonexist.html    # 404
```

### 测试 CGI

```bash
curl http://localhost:8080/cgi-bin/hello.cgi
curl "http://localhost:8080/cgi-bin/hello.cgi?name=world"
```

## 项目结构

```
├── src/
│   ├── main.c              入口，命令行参数解析
│   ├── server.c/h          网络层：socket → bind → listen → accept
│   ├── http_parser.c/h     HTTP 请求解析（请求行 + 请求头）
│   ├── http_response.c/h   HTTP 响应构建（200/404/500/400）
│   ├── static_handler.c/h  静态文件服务
│   ├── cgi_handler.c/h     CGI 执行
│   └── utils.c/h           工具函数（Content-Type 映射）
├── www/                    文档根目录
├── cgi-bin/                CGI 脚本目录
├── Makefile
└── README.md
```

## 设计要点

### 为什么用每连接一线程而不是 epoll？

pthread 模型简单直观，适合理解 HTTP 协议本身。epoll 模型会增加代码复杂度，
`connection_handler` 需要拆成回调加状态机。本项目优先保证代码可读性，
epoll 版本可作为后续优化方向。

### 为什么 CGI 子进程直接写 socket？

传统 CGI 模型中，子进程 fork 后通过 `dup2` 将 stdout 重定向到客户端 socket，
CGI 程序输出的 HTTP 响应直接发送给客户端。父进程只需 `waitpid` 等待子进程结束。
这种方式避免了父进程作为中间人转发数据的开销。

### Keep-alive 如何处理？

HTTP/1.1 默认开启 keep-alive。每个连接线程在处理完一个请求后检查
`Connection` 头部——如果是 `keep-alive` 则继续读下一个请求，
如果是 `close`（或 HTTP/1.0）则退出循环关闭连接。

## 学习参考

- [RFC 7230 - HTTP/1.1 Message Syntax and Routing](https://tools.ietf.org/html/rfc7230)
- [RFC 3875 - CGI Specification](https://tools.ietf.org/html/rfc3875)
- 《Unix 环境高级编程》（APUE）第 15 章（进程间通信）
```

- [ ] **Step 2: Commit**

```bash
cd "e:/3-Linux程序/9-网络编程/code"
git add http-server/README.md
git commit -m "docs: project README with usage and design notes"
```

---

## Self-Review Checklist

| Spec requirement | Covered in task | Status |
|---|---|---|
| server.c 网络层（socket/bind/listen/accept） | Task 2 | ✅ |
| http_parser HTTP 解析（line-by-line） | Task 3 | ✅ |
| connection_handler keep-alive 循环 | Task 2 | ✅ |
| http_response 响应构建（200/404/500/400） | Task 4 | ✅ |
| static_handler 路径穿越防护 | Task 6 | ✅ |
| static_handler Content-Type 映射 | Task 5 + Task 6 | ✅ |
| static_handler index.html 默认补全 | Task 6 | ✅ |
| cgi_handler fork+exec+环境变量 | Task 7 | ✅ |
| main.c 命令行参数 | Task 8 | ✅ |
| Makefile | Task 1 | ✅ |
| 测试用 www/index.html | Task 1 | ✅ |
| 测试用 cgi-bin/hello.cgi | Task 1 | ✅ |
| README.md | Task 10 | ✅ |
| CGI v1 只支持 GET | Task 7 (scoped to GET) | ✅ |
| 测试方案（curl 命令） | Task 9 | ✅ |

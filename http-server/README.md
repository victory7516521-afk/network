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

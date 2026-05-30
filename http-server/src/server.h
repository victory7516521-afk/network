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

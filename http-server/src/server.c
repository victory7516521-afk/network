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
#include <stdint.h>
#include <errno.h>

server_config_t g_config;

static void *connection_handler(void *arg) {
    int client_fd = (int)(intptr_t)arg;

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
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt"); close(sockfd); return -1;
    }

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
            if (errno != EINTR) perror("accept");
            continue;
        }

        printf("[连接] %s:%d\n",
               inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port));

        pthread_t tid;
        if (pthread_create(&tid, NULL, connection_handler,
                           (void *)(intptr_t)client_fd) != 0) {
            perror("pthread_create");
            close(client_fd);
            continue;
        }
        pthread_detach(tid);
    }

    close(sockfd);
    return 0;
}

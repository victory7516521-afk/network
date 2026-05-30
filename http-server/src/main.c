#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

/* Ctrl+C 时优雅退出 */
static void handle_signal(int sig) {
    (void)sig;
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
    signal(SIGPIPE, SIG_IGN);  /* 防止写已关闭的 socket 时进程被杀死 */

    /* 启动服务器 */
    return server_start();
}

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
        setenv("REQUEST_METHOD", req->method, 1);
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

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

#define CGI_BUFSIZE 65536  /* CGI 输出最大 64KB */

int serve_cgi(int client_fd, http_request_t *req, const char *cgi_dir) {
    /* ========== 1. 路径穿越防护 ========== */
    const char *script_name = req->path + 9;  /* 跳过 /cgi-bin/ */
    if (script_name[0] == '\0' || strstr(script_name, "..") != NULL) {
        send_response_404(client_fd);
        return 0;
    }

    /* ========== 2. 拼接并检查路径 ========== */
    char script_path[PATH_MAX];
    snprintf(script_path, sizeof(script_path), "%s/%s", cgi_dir, script_name);

    struct stat st;
    if (stat(script_path, &st) != 0 || access(script_path, X_OK) != 0) {
        send_response_404(client_fd);
        return 0;
    }

    /* ========== 3. 创建管道 + fork ========== */
    int pipefd[2];
    if (pipe(pipefd) < 0) {
        send_response_500(client_fd);
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]); close(pipefd[1]);
        send_response_500(client_fd);
        return -1;
    }

    if (pid == 0) {
        /* ---- 子进程：通过管道输出，不直接写 socket ---- */
        close(pipefd[0]);  /* 关闭读端 */

        setenv("SERVER_SOFTWARE", "MiniHttpd/1.0", 1);
        setenv("SERVER_PROTOCOL", "HTTP/1.1", 1);
        setenv("REQUEST_METHOD", req->method, 1);
        setenv("QUERY_STRING", req->query_string, 1);
        setenv("SCRIPT_NAME", req->path, 1);

        /* stdout → 管道，由父进程读取后封装 HTTP 响应 */
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);

        execl(script_path, script_path, NULL);
        _exit(1);  /* execl 失败才会走到这里 */
    }

    /* ---- 父进程 ---- */
    close(pipefd[1]);  /* 关闭写端 */

    /* 读取 CGI 程序的所有输出 */
    char buf[CGI_BUFSIZE];
    int total = 0;
    int n;
    while (total < CGI_BUFSIZE - 1 &&
           (n = read(pipefd[0], buf + total, CGI_BUFSIZE - 1 - total)) > 0) {
        total += n;
    }
    close(pipefd[0]);
    buf[total] = '\0';

    /* 等待子进程结束，检查 exec 是否成功 */
    int status;
    waitpid(pid, &status, 0);
    if (total == 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        /* CGI 没有输出或子进程异常退出 */
        send_response_500(client_fd);
        return 0;
    }

    /* ========== 4. 分离 CGI 响应头和响应体 ========== */
    /*
     * CGI 输出格式（两种换行风格都支持）：
     *   Content-Type: text/html\r\n    (或 \n)
     *   \r\n                           (或 \n)
     *   <html>...</html>
     * 注意：bash 的 echo 默认输出 \n，需要用 \r\n 的时候
     * 我们两种都兼容。
     */
    char *body = buf;
    int body_len = total;

    char *blank = strstr(buf, "\r\n\r\n");  /* 先找 \r\n 风格 */
    if (blank) {
        *blank = '\0';        /* 临时截断，方便用 strstr 在头中查找 */
        body = blank + 4;     /* 跳过空行，指向体 */
        body_len = total - (body - buf);
    } else {
        blank = strstr(buf, "\n\n");  /* 再找 \n 风格 */
        if (blank) {
            *blank = '\0';
            body = blank + 2;
            body_len = total - (body - buf);
        }
    }

    /* 从头部中提取 Content-Type */
    const char *content_type = "text/html";
    char *ct = strstr(buf, "Content-Type:");
    if (ct) {
        ct += 13;             /* 跳过 "Content-Type:" */
        while (*ct == ' ') ct++;
        content_type = ct;    /* 指向类型值（在 buf 中，函数返回前有效） */
    }

    /* ========== 5. 构建完整的 HTTP 响应 ========== */
    /*
     * 之前 (Bug): 子进程直接 dup2(client_fd), 输出没有 HTTP 状态行和 Content-Length
     * 现在:      父进程从管道读取输出，封装为完整 HTTP 响应
     */
    char header[512];
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %d\r\n"
        "Connection: keep-alive\r\n"
        "Server: MiniHttpd/1.0\r\n"
        "\r\n",
        content_type, body_len);

    send(client_fd, header, hlen, 0);
    if (body_len > 0)
        send(client_fd, body, body_len, 0);

    return 0;
}

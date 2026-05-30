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

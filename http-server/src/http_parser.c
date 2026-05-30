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
    req->method[sizeof(req->method) - 1] = '\0';

    /* 分离 path 和 query_string */
    char *qmark = strchr(path, '?');
    if (qmark) {
        *qmark = '\0';
        strncpy(req->path, path, sizeof(req->path) - 1);
        req->path[sizeof(req->path) - 1] = '\0';
        strncpy(req->query_string, qmark + 1, sizeof(req->query_string) - 1);
        req->query_string[sizeof(req->query_string) - 1] = '\0';
    } else {
        strncpy(req->path, path, sizeof(req->path) - 1);
        req->path[sizeof(req->path) - 1] = '\0';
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

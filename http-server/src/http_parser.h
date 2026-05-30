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

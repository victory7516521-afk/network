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

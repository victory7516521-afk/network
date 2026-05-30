#ifndef CGI_HANDLER_H
#define CGI_HANDLER_H

#include "http_parser.h"

/*
 * 处理 CGI 请求
 * 返回: 0=正常, -1=致命错误（连接断开）
 */
int serve_cgi(int client_fd, http_request_t *req, const char *cgi_dir);

#endif /* CGI_HANDLER_H */

#include "http_response.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

/* 通用响应发送函数，所有响应都经过这里 */
static void send_full_response(int client_fd, int status_code,
                                const char *status_text,
                                const char *content_type,
                                const char *body, size_t body_len) {
    char header[512];
    int n = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: keep-alive\r\n"
        "Server: MiniHttpd/1.0\r\n"
        "\r\n",
        status_code, status_text, content_type, body_len);

    send(client_fd, header, n, 0);
    if (body && body_len > 0)
        send(client_fd, body, body_len, 0);
}

void send_response_ok(int client_fd, const char *content_type,
                      const char *body, size_t body_len) {
    send_full_response(client_fd, 200, "OK",
                       content_type, body, body_len);
}

void send_response_404(int client_fd) {
    const char *body = "<html><body><h1>404 Not Found</h1></body></html>";
    send_full_response(client_fd, 404, "Not Found",
                       "text/html", body, strlen(body));
}

void send_response_500(int client_fd) {
    const char *body = "<html><body><h1>500 Internal Server Error</h1></body></html>";
    send_full_response(client_fd, 500, "Internal Server Error",
                       "text/html", body, strlen(body));
}

void send_response_400(int client_fd) {
    const char *body = "<html><body><h1>400 Bad Request</h1></body></html>";
    send_full_response(client_fd, 400, "Bad Request",
                       "text/html", body, strlen(body));
}

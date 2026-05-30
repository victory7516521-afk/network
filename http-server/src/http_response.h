#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H

#include <stddef.h>

void send_response_ok(int client_fd, const char *content_type,
                      const char *body, size_t body_len);
void send_response_404(int client_fd);
void send_response_500(int client_fd);
void send_response_400(int client_fd);

#endif /* HTTP_RESPONSE_H */

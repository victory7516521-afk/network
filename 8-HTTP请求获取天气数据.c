#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <netdb.h>

// 心知天气 API 服务器 IP（对应 api.seniverse.com）
#define SERVER_IP   "116.62.81.138"
#define SERVER_PORT 80

int main(void)
{
    //1.创建 TCP 套接字
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    //2.连接心知天气服务器（HTTP 80 端口）
    struct sockaddr_in saddr;
    memset(&saddr, 0, sizeof(saddr));
    saddr.sin_family = AF_INET;
    saddr.sin_port   = htons(SERVER_PORT);
    saddr.sin_addr.s_addr = inet_addr(SERVER_IP);
    if (connect(sockfd, (struct sockaddr *)&saddr, sizeof(saddr)) < 0)
    {
        perror("connect error");
        return -1;
    }

    //3.构造并发送 HTTP GET 请求，查询北京实时天气
    const char *request = "GET /v3/weather/now.json?key=SbslwZ6X47ih3u-bX&location=beijing&language=zh-Hans&unit=c HTTP/1.1\r\nHost: api.seniverse.com\r\n\r\n";
    if (send(sockfd, request, strlen(request), 0) < 0)
    {
        perror("send error");
        return -1;
    }

    //4.接收服务器返回的 HTTP 响应（含 JSON 天气数据）
    char buffer[1024] = {0};
    if (recv(sockfd, buffer, sizeof(buffer) - 1, 0) < 0)
    {
        perror("recv error");
        return -1;
    }
    printf("%s\n", buffer);

    return 0;
}


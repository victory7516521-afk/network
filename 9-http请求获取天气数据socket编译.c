#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    //1.建立 TCP 连接至心知天气服务器（HTTP 80 端口）
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port   = htons(80);
    saddr.sin_addr.s_addr = inet_addr("116.62.81.138");
    if (connect(sockfd, (struct sockaddr *)&saddr, sizeof(saddr)) < 0)
    {
        perror("connect error");
        return -1;
    }

    //2.发送 HTTP GET 请求，查询北京实时天气
    /*这实质上是在说：
    方法 GET → "我想拿数据"
    路径 /v3/weather/now.json?location=beijing → "我要北京天气"
    Host → 去哪个网站拿（一台服务器可以托管多个域名） */
    const char *request = "GET /v3/weather/now.json?key=SbslwZ6X47ih3u-bX&location=beijing&language=zh-Hans&unit=c HTTP/1.1\r\nHost: api.seniverse.com\r\n\r\n";
    if (send(sockfd, request, strlen(request), 0) < 0)
    {
        perror("send error");
        return -1;
    }

    //3.首次接收：读取 HTTP 响应头，获取 Content-Length
    //   部分服务器数据较大时会分多次发送，先收头再收体
    char reply[2048] = {0};
    int size = recv(sockfd, reply, sizeof(reply) - 1, 0);
    if (size < 0)
    {
        perror("recv error");
        return -1;
    }
    printf("--- HTTP 响应头 ---\n%s\n", reply);

    //4.从响应头中解析 Content-Length，确定 JSON 数据体大小
    char *p = strstr(reply, "Content-Length:");//查找字符串，返回值为第一次出现的位置。
    int data_len = 0;
    if (p)
    {
        sscanf(p, "Content-Length: %d", &data_len);
        printf("JSON 数据体长度: %d\n", data_len);
    }

    //5.二次接收：按 Content-Length 读取 JSON 数据体
    if (data_len > 0)
    {
        char body[data_len + 1];
        memset(body, 0, sizeof(body));
        recv(sockfd, body, data_len, 0);
        printf("--- JSON 数据体 ---\n%s\n", body);
    }

    return 0;
}
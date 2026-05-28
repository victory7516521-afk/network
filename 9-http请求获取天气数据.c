#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    //1.建立tcp连接
    int sockfd  = socket(AF_INET, SOCK_STREAM, 0);
    if(sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    struct sockaddr_in saddr;
    saddr.sin_family=AF_INET;
    saddr.sin_port =  htons(80);//http端80
    saddr.sin_addr.s_addr = inet_addr("116.62.81.138");
    int ret = connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if(ret < 0)
    {
        perror("connect error");
        return -1;
    }

    //2.发送http请求
    //打包http请求头http://api.seniverse.com/v3/weather/now.json?key=SbslwZ6X47ih3u-bX&location=beijing&language=zh-Hans&unit=c
    const char *request = "GET /v3/weather/now.json?key=SbslwZ6X47ih3u-bX&location=beijing&language=zh-Hans&unit=c HTTP/1.1\r\nhost:api.seniverse.com\r\n\r\n";
    int size = send(sockfd, request, strlen(request), 0);
    if(size < 0)
    {
        perror("send error");
        return -1;
    }

    //3.接收服务器响应（如果数据较大可能会分多次发送）
    char replay[2048]={0};
    size = recv(sockfd, replay, 2048, 0);
    if(size < 0)
    {
        perror("recv error");
        return -1;
    }
    printf("%s\n", replay);

    //解析应答头
    char *p = strstr(replay, "Content-Length:");
    int len = 0;
    if(p)
    {
        //解析长度
        sscanf(p, "Content-Length: %d", &len);
        printf("数据长度:%d\n", len);
    }
    //定义缓冲区存储数据
    char buffer[len];
    recv(sockfd, buffer,len, 0 );
    printf("%s\n", buffer);

    //解析json
}
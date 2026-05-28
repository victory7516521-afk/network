#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>


int main(void)
{   
    //1.创建套接字
    int sockfd = socket(AF_INET,SOCK_STREAM,0);
    if(sockfd<0)
    {
        perror("socket error\n");
        return -1;
    }

    //2.连接服务器
    struct sockaddr_in saddr;
    memset(&saddr,0,sizeof(saddr));
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(80); //http 端口号 固定的
    saddr.sin_addr.s_addr = inet_addr("116.62.81.138");
    int ret = connect(sockfd,(struct sockaddr *)&saddr,sizeof(saddr));
    if(ret<0)
    {
        perror("connect error\n");
        return -1;
    }
    //3.发送数据给服务器
    char* request="GET /v3/weather/now.json?key=SbslwZ6X47ih3u-bX&location=beijing&language=zh-Hans&unit=c HTTP/1.1\r\nhost:api.seniverse.com\r\n\r\n";
    ret = send(sockfd,request,strlen(request),0);
    if(ret<0)
    {
        perror("send error\n");
        return -1;
    }
    //4.接收服务器数据
    char buffer[1024]={0};
    ret = recv(sockfd,buffer,sizeof(buffer),0);
    if(ret<0)
    {
        perror("recv error\n");
        return -1;
    }
    printf("%s\n",buffer);

    return 0;
}


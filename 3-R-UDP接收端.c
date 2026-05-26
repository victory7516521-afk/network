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
    int sockfd  = socket(AF_INET, SOCK_DGRAM, 0);
    if(sockfd<0)
    {
        perror("socket error");
        return -1;
    }


    //2.绑定
    struct sockaddr_in addr;
    memset(&addr,0,sizeof(addr));
    //协议族，端口号， ip地址
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8888); //2字节数据--转网络字节序
    //addr.sin_addr.s_addr = inet_addr("192.168.64.178"); //指定服务器运行IP
    addr.sin_addr.s_addr = htonl(INADDR_ANY); //服务器可以运行在任务地址上
    int ret = bind(sockfd, (struct sockaddr*)&addr,sizeof(addr));
    if(ret < 0)
    {
        perror("bind error");
        return -1;
    }
    
    //3.接收数据
    char buffer[128]={0};
    struct sockaddr_in saddr;
    socklen_t len = sizeof(saddr);
    ssize_t size =  recvfrom(sockfd, buffer, 128, 0,(struct sockaddr*)&saddr, &len);
    if(size < 0)
    {
        perror("recvfrom error");
        return -1;
    }
    printf("recv:%s\n", buffer);

    //返回给客户端
    sendto(sockfd, "recv", 5, 0, (struct sockaddr*)&saddr, len);
    close(sockfd);
    return 0;
}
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

    //开启广播
    int on=1;
    int r = setsockopt(sockfd, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on));
    if(r <  0)
    {
        perror("setsockopt error");
        return -1;
    }

    //2.发送数据
    char buffer[]="hello world";
    struct sockaddr_in dest_addr;
    memset(&dest_addr,0,sizeof(dest_addr));
    //协议族，端口号， ip地址
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(8888); //2字节数据--转网络字节序
    dest_addr.sin_addr.s_addr = inet_addr("192.168.64.255");
    ssize_t size = sendto(sockfd, buffer, strlen(buffer), 0,(struct sockaddr*)&dest_addr, sizeof(dest_addr));
    if(size < 0)
    {
        perror("sendto error");
        close(sockfd);
        return -1;
    }

    while(1)
    {   
        struct sockaddr_in caddr;
        socklen_t len = sizeof(caddr);

        //接收反馈
        recvfrom(sockfd, buffer, 16, 0, (struct sockaddr*)&caddr, &len);
        printf("收到%s:反馈数据：%s\n",inet_ntoa(caddr.sin_addr), buffer);
        memset(buffer,0,sizeof(buffer));
    }

  
    close(sockfd);
    return 0;
}
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
int main(void)
{
    int sockfd = socket(AF_INET,SOCK_DGRAM,0);//套接字
    if(sockfd<0)
    {
        perror("socket error\n");
        return -1;
    }

    char msg[]="hello world";  //传输的数据
    struct sockaddr_in addr;
    memset(&addr,0,sizeof(addr));  //清零
    addr.sin_family=AF_INET;  //网络层
    addr.sin_port = htons(9999);//端口号
    addr.sin_addr.s_addr = inet_addr("192.168.64.178");//传输层
    ssize_t size = sendto(sockfd,msg,strlen(msg),0,(struct sockaddr *)&addr,sizeof(addr));//发送
    
    if(size<0)
    {   
        perror("sendto error\n"); 
        return -1;
    }
    char buffer[123];
    recvfrom(sockfd, buffer, 16, 0, NULL, NULL);
    printf("反馈数据：%s\n", buffer);
    close(sockfd);
    return 0;
}
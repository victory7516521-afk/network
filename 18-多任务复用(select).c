#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void)
{   //套接字
    int sockfd = socket(AF_INET,SOCK_STREAM,0);//监听套接字
    if(sockfd<0)
    {
        perror("sockfd error\n");
    }
    //连接到服务器
    struct sockaddr_in addr;
    memset(&addr,0,sizeof(addr));
    socklen_t len = sizeof(addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9999);
    addr.sin_addr.s_addr = inet_addr("192.168.64.178");
    int ret = connect(sockfd,(struct sockaddr *)&addr,len);
    if(ret<0)
    {
        perror("connect error\n");
        return -1;
    }else{
        printf("与服务器连接成功\n");
    }
    char recvbuffer[123]={0};
    char sendbuffer[123]={0};
    //基本文件描述符有 标准输入(scanf)0 标准输出(printf)1 标准错误2
    //所以sockfd的文件描述符是3.
    int maxfd=sockfd;
    fd_set readfds;//创建set集合
    while(1)
    {
        FD_ZERO(&readfds);//清零
        FD_SET(sockfd,&readfds);//添加到set集合中
        FD_SET(0,&readfds);

        ret = select(maxfd+1,&readfds,NULL,NULL,NULL);//阻塞一次
        if(ret<0)
        {
            perror("select error");
            continue;
        }
        if(FD_ISSET(0,&readfds))//FD_ISSET 判断集合中的fd是否有响应。
        {
            scanf("%s",sendbuffer);
            send(sockfd,sendbuffer,strlen(sendbuffer),0);
        }
        if(FD_ISSET(sockfd,&readfds))
        {
            recv(sockfd,recvbuffer,123,0);
            printf("recv：%s\n",recvbuffer);
        }


    }


    close(sockfd);
    return 0;
}
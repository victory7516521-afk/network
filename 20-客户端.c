#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void)
{
    int sockfd = socket(AF_INET,SOCK_STREAM,0);
    if(sockfd<0)
    {
        perror("socket error");
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr,0,sizeof(addr));
    socklen_t len = sizeof(addr);
    addr.sin_family=AF_INET;
    addr.sin_port=htons(9999);
    addr.sin_addr.s_addr=inet_addr("192.168.64.178");
    int ret = connect(sockfd,(struct sockaddr*)&addr,len);
    if(ret <0)
    {
        perror("connect error");
        return -1;
    }

    char sendbuf[128]={0};
    char recvbuf[128]={0};
    
    int maxfd = sockfd;
    fd_set readset;
    
    while(1)
    {
        FD_ZERO(&readset);
        FD_SET(sockfd,&readset);
        FD_SET(0,&readset);

        ret = select(maxfd+1,&readset,NULL,NULL,NULL);
        if(ret < 0)
        {
            perror("select error");
            return -1;
        }
        if(FD_ISSET(0,&readset))
        {
            scanf("%s",sendbuf);
            ret = send(sockfd,sendbuf,strlen(sendbuf),0);
            if(ret < 0)
            {
                perror("send error");
                continue;
            }
        }
        if(FD_ISSET(sockfd,&readset))
        {
            ret = recv(sockfd,recvbuf,128,0);
            if(ret < 0)
            {
                perror("recv error");
                continue;
            }
            printf("recv:%s\n",recvbuf);
        }
    }
    
}
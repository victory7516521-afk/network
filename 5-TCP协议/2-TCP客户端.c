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
    //读取服务器传输来的数据
    pid_t id = fork();
    if(id ==0)
    {

        char buffer[123]={0};
        while(1)
        {    
            ssize_t rize=read(sockfd,buffer,sizeof(buffer)-1);
            if(rize<0)
            {
                printf("客户端离线\n");
            }
            printf("接收服务器的数据:%s\n",buffer);
            memset(buffer,0,sizeof(buffer));
        }
        exit(0);

    }else
    {    //对服务器传输数据
        char buf[123]={0};
        while(1)
        {   
            scanf("%s",buf);
            write(sockfd,buf,strlen(buf));
            memset(buf,0,sizeof(buf));
        }
    }

    close(sockfd);
    return 0;
}
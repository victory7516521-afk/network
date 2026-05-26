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
    //绑定
    struct sockaddr_in addr;
    memset(&addr,0,sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9999); //端口号
    addr.sin_addr.s_addr= htonl(INADDR_ANY);//连接地址
    int ret = bind(sockfd,(struct sockaddr *)&addr,sizeof(addr));
    if(ret<0)
    {
        perror("bind error\n");
        return -1;
    }
    ret= listen(sockfd, 4);//监听，同时可以监听4个客户端
    if(ret<0)
    {
        perror("lsiten error\n");
        return -1;
    }

    struct sockaddr_in caddr;
    memset(&caddr,0,sizeof(caddr));
    socklen_t len=sizeof(caddr);
    //accept里面的成员是客户端的，caddr是客户端的IP地址。
    int clist_sockfd=accept(sockfd,(struct sockaddr *)&caddr,&len);//当没有客户端链接的时候会阻塞，并且accept的返回值是与客户端收发套接字。
    if(clist_sockfd<0)
    {
        perror("clist_sockfd error\n");
        return -1;
    }
    pid_t id = fork();
    char buf[123]={0};
    if(id == 0)
    {   while(1)
        {   
            scanf("%s",buf);
            write(clist_sockfd,buf,strlen(buf));
            memset(buf,0,sizeof(buf));
        }
        exit(0);
    }
    else
    {   
        char buffer[123]={0};
        while(1)
        {
            read(clist_sockfd,buffer,123);
            
            printf("接收客户端的数据:%s\n",buffer);//在循环里，必须要加\n

            memset(buffer,0,sizeof(buffer));
        }
        wait(NULL); 
    }
    
    
    close(sockfd);
    
    
    
    return 0;
}
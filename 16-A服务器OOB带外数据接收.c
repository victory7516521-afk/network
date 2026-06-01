#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>

int clist_sockfd=0;
void recvOOB(int sig)
{
    char p = 0;
    recv(clist_sockfd,&p,1,MSG_OOB);
    printf("带外数据:%c\n",p);
}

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
    //监听，同时可以监听4个客户端
    ret= listen(sockfd, 4);
    if(ret<0)
    {
        perror("lsiten error\n");
        return -1;
    }

    struct sockaddr_in caddr;
    memset(&caddr,0,sizeof(caddr));
    socklen_t len=sizeof(caddr);
    //接收连接,会创建一个新的套接字。accept里面的成员是客户端的，caddr是客户端的IP地址。
    clist_sockfd=accept(sockfd,(struct sockaddr *)&caddr,&len);//当没有客户端链接的时候会阻塞，并且accept的返回值是与客户端收发套接字。
    if(clist_sockfd<0)
    {
        perror("clist_sockfd error\n");
        return -1;
    }
    int rcvLowat=30;
    //设置接收数据水位线，20个字节。缓冲区先存20个字节以后在读取缓冲区。
    ret = setsockopt(clist_sockfd,SOL_SOCKET,SO_RCVLOWAT, &rcvLowat, sizeof(rcvLowat));
    if(ret<0)
    {
        perror("setsockopt error");
        return -1;
    }
    
    signal(SIGURG, recvOOB);
    fcntl(clist_sockfd,F_SETOWN,getpid());  // 指定信号的接收者（属主）
    char buffer[128]={0};
    while(1)
    {
        ret = read(clist_sockfd,buffer,sizeof(buffer));
        if(ret<=0)
        {
            perror("read error");
        }
        printf("%s\n",buffer);
        memset(buffer,0,sizeof(buffer));
    }
    close(sockfd);
    close(clist_sockfd);

    
    
    
    return 0;
}
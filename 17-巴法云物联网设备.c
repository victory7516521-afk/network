#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/select.h>
#define UID "2d4277a8a81cb094d294cbbcb67d1fb9" //设备UID需要自己替换

#define DEBUG(x) printf("%d:%s\n",__LINE__,x)
void *heart(void *arg);

int main(void)
{
    //1.创建套接字
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if(sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    //2. 连接服务器
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(8344);
    saddr.sin_addr.s_addr = inet_addr("119.91.109.180");
    int ret = connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if(ret < 0)
    {
        perror("connect error");
        return -1;
    }

   //订阅消息
    char msg[1024000] ={0};
    sprintf(msg, "cmd=1&uid=%s&topic=fSYMvpNh9001,DJx59bk2b002\r\n", UID);
   //发送订阅信息
    send(sockfd, msg, strlen(msg), 0);

   //创建一个线程发送心跳
    pthread_t id = 0;
    ret = pthread_create(&id, NULL, heart, (void *)&sockfd);
    pthread_detach(id);

    int maxfd=sockfd;
    fd_set readfd;
    
    DEBUG("未进入循环");
    int i = 0;
   while(1)
   {    
        if(i==0)
        {
            DEBUG("进入到循环");
            i=1;
        }
        FD_ZERO(&readfd);
        FD_SET(sockfd,&readfd);
        FD_SET(0,&readfd);
        ret= select(sockfd+1,&readfd,NULL,NULL,NULL);
        if(ret<0)
        {
            perror("select");
            return -1;
        }
        if(FD_ISSET(sockfd,&readfd))
        {   
            DEBUG("进入到接收状态");
            memset(msg, 0, 128);
            recv(sockfd, msg, 128, 0);
            if(recv<=0)
            {
                perror("recv error");
                return -1;
            }
            printf("%s\n", msg);
        }
        if(FD_ISSET(0,&readfd))
        {    
            char buffer[10240]={0};
            scanf("%s",buffer);
            char buff[100000]={0};
            sprintf(buff, "cmd=2&uid=%s&topic=fSYMvpNh9001&msg=%s\r\n", UID,buffer);
            ret=send(sockfd,buff,strlen(buff),0);
            memset(buffer,0,sizeof(buffer));
            if(ret<0)
            {
                perror("send");
                return -1;
            }
            
        }
   }

   close(sockfd);
}

void *heart(void *arg)
{
    int sockfd = *((int*)arg);
    while(1)
    {
        sleep(50);
         //心跳
        send(sockfd, "ping\r\n", 6, 0);
    }
}
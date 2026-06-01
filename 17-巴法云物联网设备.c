#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#define UID "2d4277a8a81cb094d294cbbcb67d1fb9" //设备UID需要自己替换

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
   char msg[128] ={0};
   sprintf(msg, "cmd=1&uid=%s&topic=fSYMvpNh9001,DJx59bk2b002\r\n", UID);
   //发送订阅信息
   send(sockfd, msg, sizeof(msg), 0);

   //创建一个线程发送心跳
    pthread_t id = 0;
    ret = pthread_create(&id, NULL, heart, (void *)&sockfd);
    pthread_detach(id);

   while(1)
   {
        memset(msg, 0, 128);
        recv(sockfd, msg, 128, 0);
        if(recv<=0)
        {
            perror("recv error");
            return -1;
        }
        printf("%s\n", msg);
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
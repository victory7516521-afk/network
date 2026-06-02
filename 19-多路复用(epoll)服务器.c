#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/epoll.h>

#define DEBUG(x) printf("%d:%s\n",__LINE__,x);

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
    //创建epoll对象
    int epfd= epoll_create(1);//里面的参数1，是固定的。
    if(epfd<0)
    {
        perror("epoll_create error");
        return -1;
    }
    //往epoll监听队列添加要监听的事件
    struct epoll_event event;
    event.events=EPOLLIN;//事件类型，触发方式-默认水平触发 ，EPOLLET 延边触发-用于高并发
    event.data.fd=sockfd;//要监听的事件
    //添加事件
    /*
      epoll_ctl 的第 3 个参数 sockfd 是操作目标
      event 里的 data 是回调时返回给你的数据 
    */
    ret=epoll_ctl(epfd,EPOLL_CTL_ADD,sockfd,&event);
    if(ret<0)
    {
        perror("add event error");
        return -1;
    }
    
    struct sockaddr_in caddr;
    memset(&caddr,0,sizeof(caddr));
    socklen_t len=sizeof(caddr);
    //监听事件
    struct epoll_event evts[10];
    int clientfd = 0;
    event.events = EPOLLIN;
    event.data.fd = 0;
    ret = epoll_ctl(epfd,EPOLL_CTL_ADD,0,&event);
    if(ret<0)
    {
        perror("add event");
        return -1;
    }
    while(1)
    {
        int num = epoll_wait(epfd,evts,10,-1);
        if(num<0)
        {
            continue;
        }
        for(int i = 0 ;i<num;i++)
        {
            if(evts[i].events == EPOLLIN && evts[i].data.fd == sockfd)
            {   //监测是否连接
                clientfd = accept(sockfd,(struct sockaddr*)&caddr,&len);
                if(clientfd<0)
                {
                    continue;
                }
                event.events = EPOLLIN;
                event.data.fd = clientfd;
                ret = epoll_ctl(epfd,EPOLL_CTL_ADD,clientfd,&event);
                if(ret<0)
                {
                    perror("add event");
                    return -1;
                }
              
            }else
            {
                //接收
                char buffer[128]={0};
                int size = read(evts[i].data.fd,buffer,128);
                if(size<0)
                {
                    //离线
                    ret = epoll_ctl(epfd, EPOLL_CTL_DEL, evts[i].data.fd, &evts[i]);
                    if(ret < 0)
                    {
                        perror("del event");
                        return -1;
                    }
                }
                printf("%s\n",buffer);
            }
            if(evts[i].data.fd==0)
            {
                //发送s
                char buffer[128]={0};
                scanf("%s",buffer);
                ret = send(clientfd,buffer,strlen(buffer),0);
                if(ret < 0)
                {
                    ret = epoll_ctl(epfd, EPOLL_CTL_DEL, evts[i].data.fd, &evts[i]);
                    if(ret < 0)
                    {
                        perror("del event");
                        return -1;
                    }
                }
            }
        }


    }


    
 
    
    return 0;
}
#include <stdio.h>
#include <sys/types.h>          /* See NOTES */
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <event2/event.h>
#include <event2/util.h>
// [注] sys/epoll.h 和 sys/wait.h 未使用，已移除（libevent 内部封装了事件机制）

#define DEBUG(x) printf("%d:%s\n",__LINE__,x)

// [注] 参数类型与定义保持一致：evutil_socket_t 而非 int
void accept_callback(evutil_socket_t sockfd , short event ,void* arg);
void read_callback(evutil_socket_t sockfd , short event , void* arg);

int main(void)
{
    int sockfd = socket(AF_INET,SOCK_STREAM,0);
    if(sockfd<0)
    {
        perror("socket error");
        return -1;
    }

    // [注] 设置 SO_REUSEADDR，防止服务器快速重启时 bind 失败
    int optval = 1;
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));//水位线

    struct sockaddr_in addr;
    memset(&addr,0,sizeof(addr));
    addr.sin_family=AF_INET;
    addr.sin_port = htons(9999);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    int ret = bind(sockfd,(struct sockaddr* )&addr,sizeof(addr));
    if(ret<0)
    {
        perror("bind error");
        return -1;
    }
    ret = listen(sockfd,5);
    if(ret<0)
    {
        perror("listen error");
        return -1;
    }

    //创建libevent对象
    struct event_base* base = event_base_new();
    // [注] 检查 event_base_new 是否成功
    if(!base)
    {
        fprintf(stderr,"event_base_new error\n");
        close(sockfd);
        return -1;
    }

    //为监听套接字创建事件
    struct event* listenEV = event_new(base,sockfd,EV_READ|EV_PERSIST, accept_callback, (void*)base);
    // [注] 检查 event_new 是否成功
    if(!listenEV)
    {
        fprintf(stderr,"event_new error\n");
        event_base_free(base);
        close(sockfd);
        return -1;
    }

    //把事件添加到libevent中
    int e_ret = event_add(listenEV,NULL);
    // [注] 检查 event_add 是否成功
    if(e_ret < 0)
    {
        fprintf(stderr,"event_add error\n");
        event_free(listenEV);
        event_base_free(base);
        close(sockfd);
        return -1;
    }

    //开启监听
    event_base_dispatch(base);//阻塞
    
    close(sockfd);
    event_free(listenEV);
    event_base_free(base);


}


/* [注] 辅助结构体，用于在回调中同时持有 event 指针和套接字 fd */
struct client_ctx {
    struct event* ev;
    evutil_socket_t fd;
};

void accept_callback(evutil_socket_t sockfd , short event ,void* arg)
{
    struct event_base* base = (struct event_base*)arg;

    int clientfd = accept(sockfd,NULL,NULL);
    if(clientfd<0)
    {
        perror("accept");
        return ;
    }

    // [注] 将客户端 socket 设为非阻塞，避免某个客户端阻塞影响其他客户端
    evutil_make_socket_nonblocking(clientfd);

    DEBUG("新接入的客户端\n");

    // [注] 创建辅助结构体，用于在 read_callback 中释放资源
    struct client_ctx* ctx = malloc(sizeof(struct client_ctx));
    if(!ctx)
    {
        perror("malloc");
        close(clientfd);
        return;
    }
    ctx->fd = clientfd;

    // [注] 将 ctx 作为回调参数传入，先创建事件再将指针回填到 ctx
    struct event* clientEV = event_new(base, clientfd, EV_READ|EV_PERSIST, read_callback, (void*)ctx);
    if(!clientEV)
    {
        fprintf(stderr,"event_new for client error\n");
        close(clientfd);
        free(ctx);
        return;
    }
    ctx->ev = clientEV;  // [注] 回填 event 指针，方便在回调中 event_free

    //把事件添加到libevent中)
    event_add(clientEV,NULL);
}

void read_callback(evutil_socket_t sockfd , short event , void* arg)
{
    struct client_ctx* ctx = (struct client_ctx*)arg;
    char buffer[128]={0};
    int ret = read(sockfd,buffer,128);
    if(ret<0)
    {
        perror("read");
        return ;
    }
    // [注] read 返回 0 表示客户端断开连接，释放资源
    if(ret == 0)
    {
        printf("%d:客户端断开连接 (fd=%d)\n",__LINE__, sockfd);
        event_del(ctx->ev);
        event_free( ctx->ev);
        close(sockfd);
        free(ctx);
        return ;
    }
    DEBUG(buffer);

}
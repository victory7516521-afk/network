/*
 * TCP 多客户端服务器 — 使用多线程处理多个客户端连接
 *
 * 工作流程：
 * 1. 创建监听套接字，绑定端口 9999
 * 2. 进入循环，每次 accept 阻塞等待客户端连接
 * 3. 每来一个客户端，创建一个线程独立处理该客户端的收发
 * 4. 主线程继续 accept 等待下一个客户端
 */

#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <pthread.h>

void* client_run(void* data);

int main(void)
{
    /* === 1. 创建监听套接字 === */
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    /* === 2. 绑定地址和端口 === */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;               // IPv4
    addr.sin_port = htons(9999);             // 监听端口 9999
    addr.sin_addr.s_addr = htonl(INADDR_ANY); // 接受任意网卡上的连接
    int ret = bind(sockfd, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0)
    {
        perror("bind error");
        return -1;
    }

    /* === 3. 开始监听 === */
    ret = listen(sockfd, 4);  // backlog = 4，等待队列最多容纳 4 个未处理连接
    if (ret < 0)
    {
        perror("listen error");
        return -1;
    }

    /* === 4. 循环接受客户端连接 === */
    while (1)
    {
        struct sockaddr_in caddr;
        memset(&caddr, 0, sizeof(caddr));
        socklen_t len = sizeof(caddr);

        /* accept 会阻塞直到有客户端接入，返回一个新的连接套接字 */
        int clist_sockfd = accept(sockfd, (struct sockaddr *)&caddr, &len);
        if (clist_sockfd < 0)
        {
            perror("accept error");
            return -1;
        }
        else
        {
            printf("客户端 %s 连接\n", inet_ntoa(caddr.sin_addr));
        }

        /* === 5. 创建线程处理该客户端 === */
        pthread_t id = 0;
        int ret = pthread_create(&id, NULL, client_run, (void *)clist_sockfd);
        if (ret < 0)
        {
            perror("pthread_create error");
            close(clist_sockfd);  // 线程创建失败，释放资源
            continue;             // 继续等待下一个客户端
        }
        /* 线程分离：线程结束后自动回收资源，无需 pthread_join */
        pthread_detach(id);
    }

    close(sockfd);
    return 0;
}

/*
 * 客户端处理线程函数
 * 从连接套接字读取数据并打印到标准输出，
 * 当客户端断开（read 返回 0 或负值）时退出线程。
 */
void* client_run(void* data)
{
    int clist_sockfd = (int)data;
    char buffer[1234] = {0};

    while (1)
    {
        /* 阻塞读取客户端发送的数据 */
        int ret = read(clist_sockfd, buffer, sizeof(buffer));

        if (ret <= 0)  // ret == 0 表示对端关闭，ret < 0 表示出错
        {
            printf("客户端离线\n");
            break;
        }
        printf("%s", buffer);
        memset(buffer, 0, sizeof(buffer));
    }

    close(clist_sockfd);
    return NULL;
}
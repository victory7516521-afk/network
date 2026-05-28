/*
 * 11-http下载图片.c
 *
 * 功能：通过HTTP协议从服务器下载一张JPEG图片并保存到本地。
 *
 * 【和浏览器下载图片的区别？】
 *   浏览器下载图片时，底层做的也是同样的事情：
 *   ① 建立TCP连接 → ② 发HTTP请求 → ③ 收HTTP响应 → ④ 把数据写成文件
 *   这个程序把浏览器的"黑盒"拆开给你看。
 *
 * 【难点】
 *   图片是二进制数据，不是文本。
 *   我们需要从HTTP响应中正确分离出"响应头"和"图片数据"两部分。
 *
 * 编译：gcc -o download_img 11-http下载图片.c
 */

#include <stdio.h>       /* printf, FILE, fopen, fwrite, fclose */
#include <sys/types.h>   /* socket 数据类型 */
#include <sys/socket.h>  /* socket, connect, send, recv */
#include <string.h>      /* strstr, strlen */
#include <arpa/inet.h>   /* sockaddr_in, inet_addr, htons */
#include <stdlib.h>      /* 标准库 */
#include <unistd.h>      /* close */

int main(void)
{
    /* ============================================
     * 第一步：建立TCP连接
     *
     * 就像打电话要先拨号一样，HTTP通信要先建立TCP连接。
     * 服务器在本机（127.0.0.1），端口80（HTTP默认端口）。
     * ============================================ */

    /* 创建socket（插座）：AF_INET=IPv4，SOCK_STREAM=TCP协议 */
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    /* 配置服务器地址 */
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;               /* IPv4（固定写法） */
    saddr.sin_port   = htons(80);              /* HTTP端口80（网络字节序） */
    saddr.sin_addr.s_addr = inet_addr("127.0.0.1"); /* 服务器IP（本机） */

    /* 发起连接 */
    int ret = connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if (ret < 0)
    {
        perror("connect error");
        return -1;
    }

    /* ============================================
     * 第二步：发送HTTP请求
     *
     * HTTP请求就是一段特定格式的文本：
     *
     *   GET /back.jpeg HTTP/1.1\r\n     ← 请求行
     *   host:127.0.0.1\r\n              ← 请求头
     *   \r\n                            ← 空行（固定结尾）
     *
     * 等价于浏览器地址栏输入: http://127.0.0.1/back.jpeg
     * ============================================ */
    const char *request = "GET /back.jpeg HTTP/1.1\r\nhost:127.0.0.1\r\n\r\n";
    int size = send(sockfd, request, strlen(request), 0);
    if (size < 0)
    {
        perror("send error");
        return -1;
    }

    /* ============================================
     * 第三步：接收HTTP响应
     *
     * HTTP响应的格式：
     *   HTTP/1.1 200 OK\r\n                ← 状态行（200=成功）
     *   Content-Length: 12345\r\n          ← 响应头（描述了图片大小等信息）
     *   Content-Type: image/jpeg\r\n
     *   \r\n                               ← 空行（分隔头和体）
     *   [图片的二进制数据...]              ← 响应体（真正的图片内容）
     *
     * 【关键问题：一次recv能收完吗？】
     *   第一次recv可能会同时收到"响应头"和"部分图片数据"，
     *   所以要先解析头，算清楚数据的总大小，然后再循环接收剩余数据。
     * ============================================ */

    /* replay 既存放响应头文本，也存放一部分图片二进制数据 */
    char replay[2048] = {0};
    size = recv(sockfd, replay, 2048, 0);
    if (size < 0)
    {
        perror("recv error");
        return -1;
    }

    /* 找空行 "\r\n\r\n"，定位响应头的结束位置 */
    char *end = strstr(replay, "\r\n\r\n");
    int headsize = end - replay + 4;  /* 头总长度 = 文本长度 + 空行4字节 */

    /* ============================================
     * 第四步：将收到的数据写入文件
     *
     * 打开 my.jpeg 文件，以写入模式("w")。
     * Linux上读写文本和二进制没区别，所以"w"就够了。
     * ============================================ */
    FILE *file = fopen("./my.jpeg", "w");
    int recvsize = 0;  /* 已成功写入文件的图片数据量 */

    /*
     * 判断第一次 recv 是否已经附带了一些图片数据
     *
     * 如果 headsize < size，说明 replay 中除了响应头，
     * 后面还跟着一部分图片数据（见下图）：
     *
     *   [HTTP/1.1 200 OK\r\n...\r\n\r\n][JFIF...binary...]
     *   ↑←── 响应头(headsize) ──→↑↑←─ 图片数据 ─→↑
     *
     * 跳过响应头，把图片数据部分写入文件
     */
    if (headsize < size)
    {
        recvsize = fwrite(replay + headsize, 1, size - headsize, file);
    }

    /* 从响应头中解析图片文件总大小 */
    char *p = strstr(replay, "Content-Length:");
    int len = 0;  /* 图片文件总大小（字节） */
    if (p)
    {
        sscanf(p, "Content-Length: %d", &len);
        printf("图片总大小: %d 字节\n", len);
    }

    /* ============================================
     * 第五步：循环接收剩余的图片数据
     *
     * 【为什么需要循环？】
     *   网络数据是分块传输的，就像水管里的水是一段一段流过来的。
     *   一次 recv 只能收到当前已经到达的数据，不一定能收完整个文件。
     *
     * 【循环条件 recvsize < len】
     *   recvsize = 已经写入文件的字节数
     *   len      = 图片文件总大小
     *   当两者相等时，说明图片已经完全下载
     *
     * 【接收策略】
     *   每次读1024字节，写入文件，累加已接收大小。
     *   对于大文件，这个循环可能会执行很多次。
     * ============================================ */
    while (recvsize < len)
    {
        char buffer[1024];                       /* 每次最多读1024字节 */
        int s = recv(sockfd, buffer, 1024, 0);   /* 从网络读取一块数据 */
        int wsize = fwrite(buffer, 1, s, file);  /* 写入本地文件 */
        recvsize += wsize;                       /* 累加已接收数据量 */
    }

    printf("图片下载完成！已保存为 my.jpeg，共 %d 字节\n", recvsize);

    /* 关闭文件和网络连接 */
    fclose(file);   /* 关闭文件（数据才会真正写入磁盘） */
    close(sockfd);  /* 关闭TCP连接 */

    return 0;
}
#include <stdio.h>       /* printf, perror */
#include <sys/types.h>   /* socket 数据类型 */
#include <sys/socket.h>  /* socket, connect, send, recv */
#include <string.h>      /* memset, strstr, memcpy */
#include <arpa/inet.h>   /* sockaddr_in, htons */
#include <stdlib.h>      /* malloc, free, strtol */
#include <unistd.h>      /* close */
#include <netdb.h>       /* gethostbyname, hostent */

/*
 * 按 Content-Length 接收响应体
 *
 * Content-Length 是 HTTP 响应头里的一个字段，告诉客户端"数据体有多长"。
 * 比如 Content-Length: 200，就表示后面还有 200 字节的数据要收。
 *
 * 这个函数做的事情：
 *   ① 从响应头中解析出 data_len（数据长度）
 *   ② 循环 recv，直到收满 data_len 字节为止
 *   ③ 打印收到的数据
 *
 * 参数：
 *   sockfd  - 和服务器的 TCP 连接
 *   p       - 指向响应头中 "Content-Length: xxx" 这串文本
 */
void content_length(int sockfd, char *p)
{
    int data_len = 0;
    sscanf(p, "Content-Length: %d", &data_len);  // 从字符串中提取数字
    printf("JSON 数据体长度: %d\n", data_len);

    if (data_len <= 0) return;

    /*
     * malloc 分配内存，而不是 char body[data_len]
     * 原因：如果 data_len 很大（比如 10MB），
     *       在栈上分配会撑爆，堆上分配更安全
     */
    char *body = malloc(data_len + 1);
    if (body == NULL) { perror("malloc error"); return; }

    int total = 0;
    while (total < data_len)  // 还没收完就继续
    {
        /*
         * recv 不一定能一次性收完所有数据（网络分包），
         * 所以要循环收，每次都把新数据接在 body 的末尾
         */
        int n = recv(sockfd, body + total, data_len - total, 0);
        if (n <= 0) { perror("recv error"); free(body); return; }
        total += n;
    }
    body[total] = '\0';  // 字符串结尾
    printf("--- JSON 数据体 ---\n%s\n", body);
    free(body);  // 用完释放，避免内存泄漏
}

/*
 * 接收 Transfer-Encoding: chunked 格式的响应体
 *
 * 什么是 chunked（分块传输）？
 *   有些服务器在发送数据之前不知道总大小（比如动态生成的内容），
 *   所以干脆把数据切成一块一块发，每块前面标上"这一块有多长"。
 *   最后发一块长度为 0 的表示"发完了"。
 *
 * 格式长这样：
 *   1a\r\n                    ← 第一块的大小（十六进制的 1a = 26 字节）
 *   xxxx...xxxx\r\n           ← 第一块的数据内容（26 字节）
 *   0\r\n                     ← 大小为 0，表示传输结束
 *   \r\n                      ← 结束后的空行
 *
 * 这个函数做的事情：
 *   ① 循环读每一块
 *   ② 把每一块的数据拼到 all 缓冲区里
 *   ③ 遇到大小为 0 的块就结束
 *   ④ 打印收到的完整数据
 */
void chunked_reply(int sockfd)
{
    printf("分块传输编码\n");

    // 用堆分配一个大缓冲区来存放所有块的数据
    char *all = malloc(65536);
    if (all == NULL) { perror("malloc error"); return; }
    int total = 0;  // 当前已收到的总字节数

    while (1)
    {
        /*
         * 每一块的头部都有一个十六进制的数，只要看服务器发送几块。
         * 如果就一块，那么就循环一次。
         * 读一行（遇到 \n 为止），这行就是当前块的大小。
         */
        char line[64] = {0};
        int pos = 0;
        while (pos < (int)sizeof(line) - 1)
        {
            char c;
            if (recv(sockfd, &c, 1, 0) <= 0) { free(all); return; }
            line[pos++] = c;
            if (c == '\n') break;  // 读到换行符，说明这一行结束了
        }

        /*
         * strtol 把字符串转成整数，base=16 表示"按十六进制解析"
         * 假设服务器传来 "1255"，那么经过 strtol 转换成 4693，
         * 此时 chunk_size 就是 4693，表示这一块有 4693 字节数据。
         */
        int chunk_size = (int)strtol(line, NULL, 16);
        if (chunk_size == 0) break;  // 收到 0，传输结束

        /*
         * 收一块数据。
         * 必须加入循环，因为 recv 不一定能一次性接收完。
         * all + total + got 的意思是：从 all 缓冲区已经存了数据的位置后面开始写。
         */
        int got = 0;
        while (got < chunk_size)
        {
            int n = recv(sockfd, all + total + got, chunk_size - got, 0);
            if (n <= 0) { free(all); return; }
            got += n;
        }
        total += got;

        // 跳过块尾的 \r\n（每块数据后面都跟着一个回车换行）
        char crlf[2];
        recv(sockfd, crlf, 2, 0);
    }

    // 跳过最终的 \r\n（所有块结束后的空行）
    char end[2];
    recv(sockfd, end, 2, 0);

    all[total] = '\0';
    printf("--- JSON 数据体 ---\n%s\n", all);
    free(all);
}

int main(void)
{
    // ========== 1. 建立 TCP 连接 ==========
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) { perror("socket error"); return -1; }

    /*
     * gethostbyname：通过域名获取 IP 地址。
     * 不用自己去 ping 域名然后手动填 IP，程序自己解析。
     * 返回的 host->h_addr 里存的就是 IP 地址的二进制形式。
     */
    struct hostent *host = gethostbyname("ali-weather.showapi.com");
    if (host == NULL) { fprintf(stderr, "域名解析失败\n"); close(sockfd); return -1; }

    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port   = htons(80);
    memcpy(&saddr.sin_addr.s_addr, host->h_addr, host->h_length);
    if (connect(sockfd, (struct sockaddr *)&saddr, sizeof(saddr)) < 0)
    { perror("connect error"); close(sockfd); return -1; }

    // ========== 2. 发送 HTTP GET 请求 ==========
    /*
     * HTTP 请求 = 请求行 + 请求头 + 空行
     *   GET /area-to-id?area=广州
     *   Host: ali-weather.showapi.com
     *   Authorization: APPCODE ...    ← 身份认证，告诉服务器"我有权限"
     *   Connection: close              ← 让服务器发完就断开
     */
    const char *request = "GET /area-to-id?area=%E5%B9%BF%E5%B7%9E HTTP/1.1\r\n"
                          "Host: ali-weather.showapi.com\r\n"
                          "Authorization: APPCODE 38262e07b9b3473abd784c57470f4ab1\r\n"
                          "Content-Type: application/json\r\n"
                          "Connection: close\r\n"
                          "\r\n";
    if (send(sockfd, request, strlen(request), 0) < 0)
    { perror("send error"); close(sockfd); return -1; }

    // ========== 3. 接收 HTTP 响应头 ==========
    /*
     * 一次读 1 个字节。
     * 这种方法慢，但好处是读到 \r\n\r\n 就停，不会多收 body 数据。
     * 如果一次读 512 字节，可能会把 body 也读进来，还要额外处理。
     */
    char header[4096] = {0};
    int total = 0;
    int n;
    while ((n = recv(sockfd, header + total, 1, 0)) > 0)
    {
        total += n;
        header[total] = '\0';

        if (strstr(header, "\r\n\r\n"))  // 找到空行 = 头结束了
            break;
    }
    printf("———— HTTP 响应头 ————\n%s\n", header);

    // ========== 4. 根据编码方式接收数据体 ==========
    /*
     * HTTP 有两种常见的数据体编码方式：
     *   ① Content-Length：服务器告诉你数据有多长，你按长度收
     *   ② Transfer-Encoding: chunked：服务器把数据切成块，一块一块发
     * 这两种是互斥的，不会同时出现。
     */
    char *p = strstr(header, "Content-Length:");
    char *chunk = strstr(header, "Transfer-Encoding: chunked");

    if (chunk != NULL)
        chunked_reply(sockfd);      // 分块传输
    else if (p != NULL)
        content_length(sockfd, p);  // 定长传输
    else
        printf("未知的传输编码\n");

    close(sockfd);
    return 0;
}

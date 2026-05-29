#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>

/*
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 程序功能：通过 HTTP 协议从 api.quotable.io 获取随机名人名言
 学习目标：演示如何"精确分离 HTTP 响应头和响应体"

 难点：recv() 一次收不完所有数据，
       而且一次 recv() 可能同时收到"部分头 + 部分体"，
       需要程序自己把头和体切开。
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
*/

/* ── 全局变量 ──────────────────────────────────────────
   作用：暂存 recv() 中多收的 body 数据。

   举例：recv() 一次收了 600 字节，
         其中头部占 400 字节，剩下 200 字节是 body。
         这 200 字节不能丢掉，先存起来等后面处理 body 时再用。
   ────────────────────────────────────────────────────*/
char leftover_body[4096];
int  leftover_len = 0;

/* ── 函数：一直接收，直到找到头部结束标记 "\r\n\r\n" ──

   HTTP 响应的格式：
     HTTP/1.1 200 OK\r\n
     Content-Length: 123\r\n
     Content-Type: application/json\r\n
     \r\n              ← 看到这个空行，头部就结束了
     {"data": ...}     ← 后面全是 body

   这个函数的特点：
   1. 每次收 512 字节，拼到 buf 尾部
   2. 每收一次就检查 buf 里有没有 "\r\n\r\n"
   3. 找到后把多收的 body 存到 leftover_body 中
   4. 只返回头部长度
   ────────────────────────────────────────────────────*/
int recv_until_double_crlf_save(int sockfd, char *buf, int buf_size)
{
    int total = 0;
    char *crlf_pos;

    while (total < buf_size - 1)              // 防止 buf 撑爆，留一个字节放 '\0'
    {
        int n = recv(sockfd, buf + total, 512, 0);  // 每次最多收 512 字节
        if (n <= 0)                                   // n=0 连接关闭，n<0 出错
        {
            return -1;
        }

        total += n;
        buf[total] = '\0';                     // 拼成字符串，方便 strstr 查找

        crlf_pos = strstr(buf, "\r\n\r\n");    // 找头部结束标记
        if (crlf_pos != NULL)
        {
            /* 一个 tricky 的地方 ── 计算头部实际长度
               举例：buf = "HTTP/1.1 200 OK\r\n...\r\n\r\n{...}"
                      crlf_pos 指向 "\r\n\r\n" 的开头
                      所以 (crlf_pos - buf) 得到偏移量（开头到 \r\n\r\n 的距离）
                      再 +4 是因为 "\r\n\r\n" 本身占 4 个字节
            */
            int header_len = (crlf_pos - buf) + 4;

            /* 另一个 tricky 的地方 ── 这次收的数据可能超过头部
               比如头部 400 字节，但 recv() 收了 600 字节
               多出来的 200 字节其实是 body 的开头，不能丢
            */
            leftover_len = total - header_len;
            if (leftover_len > 0)
            {
                // 把多收的 body 数据保存到全局变量，等会儿用
                memcpy(leftover_body, buf + header_len, leftover_len);
                leftover_body[leftover_len] = '\0';
            }

            return header_len;    // 只返回头部的长度，body 后面单独收
        }
    }

    return total;                 // 没找到 "\r\n\r\n"（不太可能发生）
}

int main(void)
{
    /* ═══════════ 第 1 步：创建 TCP 套接字 ═══════════ */
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    /* ═══════════ 第 2 步：连接 HTTP 服务器 ═══════════ */
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port   = htons(80);                     // HTTP 默认端口 80
    saddr.sin_addr.s_addr = inet_addr("13.248.144.105"); // api.quotable.io 的 IP

    if (connect(sockfd, (struct sockaddr *)&saddr, sizeof(saddr)) < 0)
    {
        perror("connect error");
        return -1;
    }

    /* ═══════════ 第 3 步：发送 HTTP 请求 ═══════════
       请求格式：方法 + 路径 + 协议版本 + 头部 + 空行

       注意：这里加了 Connection: close
       意思是"服务器发完数据后就断开连接"
       这样我们 recv() 返回 0 时就表示数据收完了
       如果不加，服务器可能会保持连接，我们就不知道何时收完
    */
    const char *request = "GET /random HTTP/1.1\r\n"
                          "Host: api.quotable.io\r\n"
                          "Connection: close\r\n"
                          "\r\n";                      // 头部的结束空行，必不可少

    if (send(sockfd, request, strlen(request), 0) < 0)
    {
        perror("send error");
        return -1;
    }

    /* ═══════════ 第 4 步：接收并解析 HTTP 响应头 ═══════════
       用自定义函数 recv_until_double_crlf_save：
       - 一直 recv() 直到找到 "\r\n\r\n"
       - 返回头部的长度
       - 多收的 body 数据已存到 leftover_body 中
    */
    char header[4096] = {0};
    leftover_len = 0;
    int header_len = recv_until_double_crlf_save(sockfd, header, sizeof(header));

    if (header_len < 0)
    {
        perror("recv header error");
        return -1;
    }

    /* 在 "\r\n\r\n" 位置截断字符串，方便打印纯头部 */
    char *ret = strstr(header, "\r\n\r\n");
    if (ret == NULL)
    {
        printf("错误：未找到 \\r\\n\\r\\n\n");
        return -1;
    }

    int header_end_pos = (ret - header) + 4;  // 偏移量 + 4 得到头部总长度
    header[header_end_pos] = '\0';            // 截断，这样 printf 只打印头部

    printf("--- HTTP 响应头 ---\n%s\n", header);
    printf("头部长度: %d 字节\n", header_end_pos);

    /* ═══════════ 第 5 步：接收响应体（JSON 数据） ═══════════
       分两步：
       1. 先把第 4 步中多收的 leftover 拷贝过来
       2. 继续 recv() 直到服务器关闭连接（recv 返回 0）
    */
    char body[2048] = {0};
    int body_len = 0;

    if (leftover_len > 0)
    {
        memcpy(body, leftover_body, leftover_len);
        body_len = leftover_len;
    }

    int n;
    while ((n = recv(sockfd, body + body_len, sizeof(body) - body_len - 1, 0)) > 0)
    {
        body_len += n;
    }

    if (n < 0)
    {
        perror("recv body error");
        return -1;
    }

    body[body_len] = '\0';
    printf("--- JSON 数据体 ---\n%s\n", body);

    /* ═══════════ 第 6 步：验证数据完整性 ═══════════
       从响应头中取出 Content-Length，和实际收到的 body 长度对比
       如果一致说明数据收全了
    */
    char *p = strstr(header, "Content-Length:");
    if (p)
    {
        int data_len = 0;
        sscanf(p, "Content-Length: %d", &data_len);
        printf("Content-Length: %d 字节\n", data_len);

        if (body_len == data_len)
        {
            printf("✅ 数据体接收完整！\n");
        }
        else
        {
            printf("⚠️ 数据体: 收到 %d / %d 字节\n", body_len, data_len);
        }
    }

    close(sockfd);
    return 0;
}
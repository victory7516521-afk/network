#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>

// 全局变量保存多余的 body 数据
char leftover_body[4096];
int leftover_len = 0;

int recv_until_double_crlf_save(int sockfd, char *buf, int buf_size)
{
    int total = 0;
    char *crlf_pos;
    
    while (total < buf_size - 1)
    {
        int n = recv(sockfd, buf + total, 512, 0);//recv接收成功返回实际接收到的字节数。
        if (n <= 0)
        {
            return -1;
        }
        
        total += n;
        buf[total] = '\0';
        
        crlf_pos = strstr(buf, "\r\n\r\n");
        if (crlf_pos != NULL)
        {
            // 计算头部的长度
            //buf此时指向的是头地址，而crlf_pos指向的是尾地址
            int header_len = (crlf_pos - buf) + 4;
            
            // 计算多余的 body 数据长度
            leftover_len = total - header_len;//total是总字节长度
            if (leftover_len > 0)
            {
                // 保存多余的 body 数据
                //把buf里面其余的数据复制到leftover_body里面
                memcpy(leftover_body, buf + header_len, leftover_len);
                leftover_body[leftover_len] = '\0';
            }
            
            // 只返回头部长度
            return header_len;
        }
    }
    
    return total;
}

int main(void)
{
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port   = htons(80);
    saddr.sin_addr.s_addr = inet_addr("13.248.144.105");
    
    if (connect(sockfd, (struct sockaddr *)&saddr, sizeof(saddr)) < 0)
    {
        perror("connect error");
        return -1;
    }

    // 注意：这里必须加上 Connection: close
    const char *request = "GET /random HTTP/1.1\r\n"
                          "Host: api.quotable.io\r\n"
                          "Connection: close\r\n"
                          "\r\n";
    
    if (send(sockfd, request, strlen(request), 0) < 0)
    {
        perror("send error");
        return -1;
    }
   
    char header[4096] = {0};
    leftover_len = 0;
    int header_len = recv_until_double_crlf_save(sockfd, header, sizeof(header));
    
    if (header_len < 0)
    {
        perror("recv header error");
        return -1;
    }
    // 查找 "\r\n\r\n"
    char *ret = strstr(header, "\r\n\r\n");
    if (ret == NULL)  // 注意：判断是否为 NULL，不是 < 0
    {
        printf("错误：未找到 \\r\\n\\r\\n\n");
        return -1;
    }

    // 计算头部长度（到 "\r\n\r\n" 结束）
    int header_end_pos = (ret - header) + 4;  // ret - header 是偏移量

    // 方法1：在 "\r\n\r\n" 后面加 '\0'，截断头部
    header[header_end_pos] = '\0';

    printf("--- HTTP 响应头 ---\n%s\n", header);
    printf("头部长度: %d 字节\n", header_end_pos);
    
    // 接收剩余的 body
    char body[2048] = {0};
    int body_len = 0;
    
    // 先复制 leftover 中保存的 body 数据
    if (leftover_len > 0)
    {
        memcpy(body, leftover_body, leftover_len);
        body_len = leftover_len;
    }
    
    // 继续接收剩余的数据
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
    
    // 验证完整性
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
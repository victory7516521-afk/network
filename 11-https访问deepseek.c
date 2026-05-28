/*
 * 12-https访问deepseek.c
 *
 * 功能：使用HTTPS（SSL/TLS）协议访问DeepSeek API，调用其聊天补全接口
 * 演示了：
 *   1. TCP套接字连接
 *   2. OpenSSL库的初始化与使用
 *   3. HTTPS POST请求的构建与发送
 *   4. 响应数据的接收
 *
 * 编译：gcc -o deepseek 12-https访问deepseek.c -lssl -lcrypto
 */

#include <stdio.h>
#include <sys/types.h>    /* socket() 所需类型 */
#include <sys/socket.h>   /* socket、connect 等套接字函数 */
#include <string.h>       /* memset、strlen、snprintf */
#include <arpa/inet.h>    /* sockaddr_in、inet_addr、htons */
#include <stdlib.h>       /* abort */
#include <unistd.h>       /* close */
#include <openssl/ssl.h>  /* SSL/TLS 相关函数 */
#include <openssl/err.h>  /* 错误处理 */

/* 配置宏 - 请替换为你的真实密钥 */
#define API_KEY "sk-e02bf6e8953d433e86aeca3fc351fcd6"  // TODO: 替换为自己的DeepSeek API密钥
#define HOST   "api.deepseek.com"                       // API主机名
#define PORT   "443"                                    // HTTPS默认端口
#define PATH   "/chat/completions"                      // 聊天补全API路径


int main(void)
{
    /* ========== 1. 建立TCP连接 ========== */
    // 创建TCP套接字（IPv4 + TCP）
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return -1;
    }

    // 配置服务器地址结构
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;                    // IPv4地址族
    saddr.sin_port   = htons(443);                 // HTTPS端口443（网络字节序）
    saddr.sin_addr.s_addr = inet_addr("171.108.209.197"); // DeepSeak API IP地址

    // 发起TCP连接
    int ret = connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if (ret < 0)
    {
        perror("connect error");
        return -1;
    }

    /* ========== 2. 初始化OpenSSL库 ========== */
    SSL_library_init();           /* 初始化SSL库，加载支持的SSL/TLS算法 */
    OpenSSL_add_all_algorithms(); /* 加载所有加密/哈希算法 */
    SSL_load_error_strings();     /* 加载错误描述字符串（方便用ERR_print_errors打印） */

    /* ========== 3. 创建SSL上下文与方法 ========== */
    const SSL_METHOD* method = TLS_client_method(); /* 获取TLS客户端方法（自动协商最高版本） */
    SSL_CTX* ctx = SSL_CTX_new(method);             /* 根据方法创建SSL上下文（CTX） */
    if (!ctx) {
        ERR_print_errors_fp(stderr);                /* 打印OpenSSL错误栈 */
        abort();                                    /* 上下文创建失败，直接终止 */
    }

    /* ========== 4. 创建SSL对象并绑定到socket ========== */
    SSL* ssl = SSL_new(ctx);    /* 从上下文创建一个新的SSL连接对象 */
    SSL_set_fd(ssl, sockfd);    /* 将SSL对象与已连接的TCP套接字绑定 */

    /* ========== 5. 进行SSL/TLS握手（建立加密通道） ========== */
    if (SSL_connect(ssl) <= 0) {
        ERR_print_errors_fp(stderr);
        close(sockfd);
        SSL_free(ssl);
        SSL_CTX_free(ctx);
        return 1;
    }

    /* ========== 6. 构建POST请求 ========== */
    char request[4096];

    // API请求的JSON数据体
    char *post_data = "{"
        "\"model\": \"deepseek-v4-pro\","
        "\"messages\": ["
          "{\"role\": \"system\", \"content\": \"You are a helpful assistant.\"},"
          "{\"role\": \"user\", \"content\": \"编写一个乘法表?\"}"
        "],"
        "\"thinking\": {\"type\": \"enabled\"},"
        "\"reasoning_effort\": \"high\","
        "\"stream\": false"
      "}";

    // 组装完整的HTTP POST请求（含请求行、请求头、请求体）
    snprintf(request, sizeof(request),
        "POST %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Content-Type: application/json\r\n"
        "Authorization: Bearer %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n\r\n"
        "%s",
        PATH, HOST, API_KEY, strlen(post_data), post_data);

    /* ========== 7. 通过SSL发送HTTPS请求 ========== */
    int bytes_sent = SSL_write(ssl, request, strlen(request));
    if (bytes_sent <= 0) {
        printf("Failed to send request: %d\n", SSL_get_error(ssl, bytes_sent));
        ERR_print_errors_fp(stderr);
        return -1;
    }

    /* ========== 8. 通过SSL读取HTTPS响应（循环读取直到返回0或负数） ========== */
    char response[4096];
    int bytes_read;
    while ((bytes_read = SSL_read(ssl, response, sizeof(response) - 1)) > 0) {
        response[bytes_read] = '\0';  /* 添加字符串结束符 */
        printf("%s", response);       /* 打印响应内容 */
    }

    /* ========== 9. 清理资源 ========== */
    SSL_shutdown(ssl);     /* 关闭SSL连接，发送close_notify */
    SSL_free(ssl);         /* 释放SSL对象 */
    close(sockfd);         /* 关闭底层TCP套接字 */
    SSL_CTX_free(ctx);     /* 释放SSL上下文 */
    EVP_cleanup();         /* 清理OpenSSL全局加密算法状态 */

    return 0;
}

//gcc -o deepseek 12-https访问deepseek.c  -lssl -lcrypto

/*
 * 13-ota应用升级.c
 *
 * 功能：模拟嵌入式设备的OTA（Over-The-Air，空中升级）过程。
 *
 * 【什么是OTA？】
 *   就像手机系统"设置→检查更新→下载→安装"的流程。
 *   本程序通过网络从服务器获取新版本，并切换到新程序运行。
 *
 * 【升级流程】
 *   ① 连接服务器 → ② 请求版本号 → ③ 对比本地版本
 *   ④ 版本不同则下载新程序文件 → ⑤ 切换到新程序
 *
 * 编译：gcc -o ota 13-ota应用升级.c
 */

#include <stdio.h>       /* printf, FILE, fwrite, fclose */
#include <sys/types.h>   /* socket 相关数据类型 */
#include <sys/socket.h>  /* socket, connect, send, recv */
#include <string.h>      /* memset, strstr, strlen, strcmp */
#include <arpa/inet.h>   /* sockaddr_in, inet_addr, htons */
#include <stdlib.h>      /* system */
#include <unistd.h>      /* close, execl, sleep */

/* 当前程序的本地版本号（模拟嵌入式设备的当前固件版本） */
const char *vstr = "app1.0";


/*
 * get_version - 从服务器获取最新版本号
 *
 * 【作用】连接服务器，请求 /version 路径，解析出最新的版本名称
 * 【返回】通过参数 version 输出结果（如 "app1.1"）
 *
 * 参数:
 *   version - [输出] 存放返回的版本号字符串
 *   host    - 服务器IP地址
 *   port    - 服务器端口
 */
void get_version(char *version, const char *host, unsigned short port)
{
    /* ========== 第一步：创建TCP连接 ========== */
    /* 知识点：socket = 插座，AF_INET=IPv4，SOCK_STREAM=TCP */
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return;  /* 注意：这里没有return，继续执行会出问题，实际开发需处理 */
    }

    /* 配置服务器的IP和端口信息 */
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;          /* IPv4地址族（固定写法） */
    saddr.sin_port   = htons(port);      /* 端口，htons转为网络字节序 */
    saddr.sin_addr.s_addr = inet_addr(host); /* 字符串IP转成二进制 */

    /* 发起连接（就像打电话拨号） */
    int ret = connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if (ret < 0)
    {
        perror("connect error");
        close(sockfd);
        return;
    }

    /* ========== 第二步：发送HTTP请求 ========== */
    /*
     * HTTP请求本质是一段固定格式的文本：
     *   GET /version HTTP/1.1\r\n    ← 请求行：方法 路径 协议版本
     *   host:127.0.0.1\r\n           ← 请求头：告诉服务器要访问哪个域名
     *   \r\n                         ← 空行：表示请求头结束
     *
     * 这等价于在浏览器地址栏输入: http://127.0.0.1/version
     */
    const char *request = "GET /version HTTP/1.1\r\nhost:127.0.0.1\r\n\r\n";
    int size = send(sockfd, request, strlen(request), 0);
    if (size < 0)
    {
        perror("send error");
        close(sockfd);
        return;
    }

    /* ========== 第三步：接收服务器响应 ========== */
    /*
     * HTTP响应格式：
     *   HTTP/1.1 200 OK\r\n                ← 状态行（200=成功）
     *   Content-Length: 123\r\n            ← 响应头
     *   Content-Type: text/plain\r\n
     *   \r\n                               ← 空行（头尾分隔）
     *   [app1.1]                           ← 响应体（真正的数据）
     */
    char replay[2048] = {0};
    size = recv(sockfd, replay, 2048, 0);
    if (size < 0)
    {
        perror("recv error");
        close(sockfd);
        return;
    }

    /* 查找空行 "\r\n\r\n"，空行之后就是响应体（真正的内容） */
    char *p = strstr(replay, "\r\n\r\n");
    if (p != NULL)
    {
        p += 4;                           /* 跳过空行，指向响应体开头 */
        /*
         * sscanf 格式说明：
         *   [    ← 匹配左方括号
         *   %[^]] ← 读取直到遇到']'，^表示"取反"，即读所有不是]的字符
         *   ]    ← 匹配右方括号
         * 所以 [app1.1] 会解析出 app1.1
         */
        sscanf(p, "[%[^]]", version);
    }

    /* TCP通信结束，关闭连接 */
    close(sockfd);
}

/*
 * get_app - 从服务器下载应用程序文件（固件包）
 *
 * 【作用】下载服务器上的新版本程序文件（如 app1.1），保存到本地磁盘
 * 【难点】程序文件是二进制数据，不是文本，所以需要：
 *   ① 从 HTTP 响应中分离出"响应头"和"文件数据"
 *   ② 用循环多次 recv 接收大文件（网络数据是分片到达的）
 *
 * 参数:
 *   appname - 要下载的文件名（同时也是服务器上的路径）
 *   host    - 服务器IP地址
 *   port    - 服务器端口
 */
void get_app(const char *appname, const char *host, unsigned short port)
{
    /* ========== 第一步：创建TCP连接 ========== */
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket error");
        return;
    }

    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port   = htons(port);
    saddr.sin_addr.s_addr = inet_addr(host);
    int ret = connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if (ret < 0)
    {
        perror("connect error");
        close(sockfd);
        return;
    }

    /* ========== 第二步：发送HTTP请求，请求下载文件 ========== */
    /*
     * 请求下载服务器上的文件（比如 app1.1），路径从参数传入
     * 等价于浏览器访问: http://127.0.0.1/app1.1
     */
    char request[128] = {0};
    //把服务器新版本的文件名写入到http请求文本格式中。
    sprintf(request, "GET /%s HTTP/1.1\r\nhost:127.0.0.1\r\n\r\n", appname);
    int size = send(sockfd, request, strlen(request), 0);
    if (size < 0)
    {
        perror("send error");
        close(sockfd);
        return;
    }

    /* ========== 第三步：接收HTTP响应 ========== */
    /*
     * 第一次 recv 可能同时收到"响应头"和"部分文件数据"两个部分
     * 接收到的内容模型：
     *   [HTTP/1.1 200 OK\r\nContent-Length: 5000\r\n\r\n][文件二进制数据...]
     *   └────── 响应头（文本） ──────┘└─────── 数据（二进制） ────────┘
     */
    char replay[2048] = {0};
    size = recv(sockfd, replay, 2048, 0);
    if (size < 0)
    {
        perror("recv error");
        close(sockfd);
        return;
    }

    /* 找到空行位置，计算响应头长度 */
    char *end = strstr(replay, "\r\n\r\n");
    if(end==NULL)
    {
        printf("strstr error\n");
        close(sockfd);
        return ;
    }
    int headsize = end - replay + 4;   /* 头长度 = 头文本 + 空行(4字节) */

    /* ========== 第四步：将收到的数据写入文件 ========== */
    /*
     * fopen("app1.1", "w") → 以"写"模式打开/创建文件
     * 注意：文件是二进制程序，但这里用了 "w" 而不是 "wb"，
     *       在Linux上两者没区别，Windows上需要 "wb"
     */
    FILE *file = fopen(appname, "w");
    if(fopen==NULL)
    {
        perror("fopen error\n");
        close(sockfd);
        return ;
    }
    int recvsize = 0;  /* 已接收的文件数据总量 */

    /* 如果第一次 recv 除了响应头之外，还附带了一些文件数据 */
    if (headsize < size)
    {
        /* 从 replay 中跳过响应头，把后面的文件数据写入文件 */
        recvsize = fwrite(replay + headsize, 1, size - headsize, file);
    }

    /* 从响应头中解析文件总大小 */
    char *p = strstr(replay, "Content-Length:");
    int len = 0;  /* 文件总大小（字节） */
    if (p)
    {
        //Content-Length: 是整个数据的总字节数，不带头长度
        sscanf(p, "Content-Length: %d", &len);
        printf("文件总大小:%d 字节\n", len);
    }

    /*
     * ========== 第五步：循环接收剩余数据 ==========
     *
     * 为什么要用循环？
     *   网络传输就像水管流水，数据是一块一块到达的。
     *   recv() 一次不一定能收完整个文件，需要反复接收直到收完。
     *
     * 循环条件: recvsize < len
     *   recvsize = 已写入文件的数据量
     *   len      = 文件总大小
     *   当两者相等时，说明文件下载完成了
     */
    while (recvsize < len)
    {
        char buffer[1024];                    /* 每次接收1024字节 */
        int s = recv(sockfd, buffer, 1024, 0);  /* 从socket读取数据 */
        int wsize = fwrite(buffer, 1, s, file); /* 写入本地文件 */
        recvsize += wsize;                      /* 累计已接收大小 */
    }

    printf("文件下载完成，共 %d 字节\n", recvsize);
    fclose(file);   /* 关闭文件，确保数据完全写入磁盘 */
    close(sockfd);  /* 关闭TCP连接 */
}

int main(void)
{
    /* ================================================
     * 主流程：模拟设备开机后的OTA升级检查
     *
     * 逻辑：
     *   ① 从服务器获取"最新版本号"
     *   ② 和本地版本对比
     *   ③ 版本不同 → 下载新程序 → 切换到新程序运行
     *   ④ 版本相同 → 无需操作
     * ================================================ */

    /* ---------- 第一步：检查服务器上的最新版本 ---------- */
    char version[16] = {0};                /* 存放从服务器获取的版本号 */
    get_version(version, "127.0.0.1", 80); /* 请求 http://127.0.0.1/version */
    //传数组名到函数，传的是地址。函数里通过这个地址写数据，写的是 main 里的那块内存，所以 main 能看到变化。
    /*
     * strcmp 比较两个字符串：
     *   相等 → 返回 0（版本一致，无需升级）
     *   不等 → 返回非0（有新版本，开始升级）
     */
    if (strcmp(vstr, version) == 0)
    {
        printf("当前已是最新版本: %s\n", version);
    }
    else
    {
        /* ---------- 第二步：有新版本，开始下载 ---------- */
        printf("发现新版本: %s，正在下载更新...\n", version);

        /*
         * get_app 从服务器下载新版的程序文件（如 app1.1）
         * 下载到当前目录，文件名就是 version 的值
         */
        get_app(version, "127.0.0.1", 80);

        /* ---------- 第三步：切换到新程序 ---------- */
        /*
         * execl - 用新程序替换当前进程
         *
         * 效果：当前程序终止，新程序（app1.1）开始运行
         * 就像手机升级后自动重启进入新系统
         *
         * 参数说明：
         *   第一个参数：新程序的路径
         *   第二个参数：argv[0]（程序名）
         *   NULL      ：参数列表结束
         */
        execl(version, version, NULL);

        /*
         * 注意：execl 如果成功，下面的代码永远不会执行！
         * 只有 execl 失败时才会继续（比如文件不存在）
         */
        sleep(3);
        printf("更新成功\n当前版本是:%s\n", version);
    }

    /* 打印当前版本信息（用于调试确认） */
    // printf("这个版本是1.1版本 2026-5-28 17:08\n");
}

/*
╔══════════════════════════════════════════════════════════════════╗
║                    本文件知识点汇总                                ║
╚══════════════════════════════════════════════════════════════════╝

┌─────────────────────────────────────────────────────────────────┐
│ 一、C语言基础                                                    │
├─────────────────────────────────────────────────────────────────┤
│  头文件包含     #include <stdio.h> 等                            │
│  函数定义       void get_version(char *v, const char *h, ...)    │
│  指针参数       char *version 作为输出参数，通过地址修改主调变量    │
│  数组定义       char version[16] = {0}                           │
│  结构体         struct sockaddr_in saddr                         │
│  指针运算       end - replay 计算偏移量                           │
│  const 常量     const char *vstr = "app1.0"                      │
│  sprintf        sprintf(request, "GET /%s ...", appname)         │
│  sscanf         sscanf(p, "[%[^]]", version) → 从格式化字符串提取 │
│  字符串处理     strstr 查找子字符串、strcmp 比较字符串、strlen 取长度   │
│  文件操作       fopen / fwrite / fclose                          │
│  变长数组       char buffer[1024]                                │
│  while 循环     循环 recv 直到收完所有数据                         │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│ 二、网络编程（TCP/IP）                                           │
├─────────────────────────────────────────────────────────────────┤
│  socket()     创建 TCP 套接字（AF_INET=IPv4, SOCK_STREAM=TCP）  │
│  sockaddr_in  配置 IPv4 地址和端口的结构体                        │
│  htons()      主机字节序 → 网络字节序（大端）                     │
│  inet_addr()  点分十进制IP字符串 → 32位二进制                    │
│  connect()    向服务器发起 TCP 连接（三次握手）                   │
│  send()       通过已连接 socket 发送数据                          │
│  recv()       从 socket 接收数据（可能分多次到达）                │
│  close()      关闭 socket 释放资源                               │
│  阻塞IO       recv 默认阻塞，直到有数据或连接断开才返回            │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│ 三、HTTP 协议                                                    │
├─────────────────────────────────────────────────────────────────┤
│  请求格式：  GET /路径 HTTP/1.1\r\nhost:IP\r\n\r\n              │
│  响应格式：  HTTP/1.1 200 OK\r\n头字段\r\n\r\n响应体             │
│  状态行      200 OK 表示请求成功                                  │
│  响应头      Content-Length 标明响应体大小（字节）                │
│  空行分隔    \r\n\r\n 是响应头和响应体的分界线                    │
│  响应头分离  用 strstr 找到 \r\n\r\n，之前的算头，之后的算体      │
│  大文件下载   循环 recv 直到收满 Content-Length 指定的字节数      │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│ 四、Linux 系统编程                                               │
├─────────────────────────────────────────────────────────────────┤
│  perror()    打印上一个系统调用的错误信息                         │
│  文件描述符   socket() 返回的 int 就是文件描述符                   │
│  execl()     用新程序替换当前进程映像（OTA 升级的核心）            │
│              成功 → 旧进程消失，新进程运行                        │
│              失败 → 继续执行后续代码                              │
│  sleep()     让进程暂停指定秒数                                   │
│  文件IO      fopen/fwrite/fclose 操作本地文件                     │
│  返回值检查  系统调用失败通常返回 -1 或 NULL，需用 perror 查原因    │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│ 五、嵌入式 OTA 升级逻辑                                           |
├─────────────────────────────────────────────────────────────────┤
│  ① 检查版本   连接服务器获取最新版本号                             │
│  ② 版本对比   strcmp 比较本地版本和服务器版本                      │
│  ③ 下载固件   从服务器下载新版本的程序文件                         │
│  ④ 替换运行   execl 切换到新程序，完成升级                         │
│  关键点       升级过程中掉电 / 下载不完整需要做容错处理             │
└─────────────────────────────────────────────────────────────────┘
*/
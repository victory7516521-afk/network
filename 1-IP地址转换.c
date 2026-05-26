//已知IP （"192.168.64.1"），在网络上传输使用32位整型数(网络字节序)

#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int main(void)
{
    char *ip = "192.168.64.1";
    //1100 0000 1010 1000 0100 0000 0000 0001  === 3,232,251,905  小端 ，高字节位的地址在低位。
    //0000 0001 0100 0000 1010 1000 1100 0000  === 21,014,720     大端 ，高字节位的地址在高位。
    in_addr_t addr =  inet_addr(ip);  //把字符串IP转换为32位的网络字节序ip地址，就是大端变成小端。
    //网络字节序就是小端模式。
    printf("%u\n", addr);

    //已知32位网络字节序IP地址， 转字符串显示
    struct in_addr in = {addr};
    char *ipstr = inet_ntoa(in);
    printf("%s\n", ipstr);

}
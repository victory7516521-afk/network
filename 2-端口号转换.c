#include <stdio.h>
#include <arpa/inet.h>


/*
uint32_t htonl(uint32_t hostlong); h主机  to--> n网络， l-长整形32位
uint16_t htons(uint16_t hostshort);
uint32_t ntohl(uint32_t netlong);
uint16_t ntohs(uint16_t netshort);
*/


int main(void)
{
    unsigned short  port = 0x1234;
    unsigned short net =  htons(port); //将16位整数从主机字节序转为网络字节序。等待被传送到网络
    printf("%x\n",net);

}
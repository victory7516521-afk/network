#include <stdio.h>
#include "cJSON.h"


//{"name":"张三","tel":"1121","age":18, "score":[90,100,80]}

int main(void)
{
    //创建json对象 {}
    cJSON *root = cJSON_CreateObject();
    //往对象中添加键值对
    cJSON_AddItemToObject(root, "name", cJSON_CreateString("张三"));
    cJSON_AddItemToObject(root, "tel", cJSON_CreateString("1121"));
    cJSON_AddItemToObject(root, "age", cJSON_CreateNumber(18));

    //创建一个数组
    int s[]={90,100,80};
    cJSON *array = cJSON_CreateIntArray(s, 3);
    //把数组添加到对象中
    cJSON_AddItemToObject(root, "score", array);

    char *p = cJSON_Print(root);
    printf("%s\n", p);
    cJSON_Delete(root);
}
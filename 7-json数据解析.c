#include <stdio.h>
#include "cJSON.h"


char *p = "{\"name\":\"张三\",\"tel\":\"1121\",\"age\":18, \"score\":[90,100,80]}";//必须要加\"name\"  转义字符,两个斜杠

int main(void)
{
    //把字符串数据转cjson数据（对象）
    cJSON* root = cJSON_Parse(p);
    if(root == NULL)
    {
        perror("json数据错误");
        return -1;
    }

    //解析键值对
    cJSON *tmp = cJSON_GetObjectItem(root,"name");
    printf("%s\n", tmp->valuestring);
    tmp = cJSON_GetObjectItem(root,"tel");
    printf("%s\n", tmp->valuestring);
    tmp = cJSON_GetObjectItem(root,"age");
    printf("%d\n", tmp->valueint);

    //解析分数
    tmp = cJSON_GetObjectItem(root,"score");
    int size = cJSON_GetArraySize(tmp);
    for(int i=0; i<size ; i++)
    {
        cJSON* obj = cJSON_GetArrayItem(tmp,i);
        printf("%d\n", obj->valueint);
    }

    cJSON_Delete(root);
}
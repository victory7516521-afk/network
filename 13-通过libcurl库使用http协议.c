#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>

// 回调函数：接收服务器返回的数据
size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t total_size = size * nmemb;
    strncat((char*)userp, (char*)contents, total_size);
    return total_size;
}

int main(void) {
    CURL *curl;
    CURLcode res;
    char response[8192] = {0};
    
    // 你的AppCode
    const char *appcode = "38262e07b9b3473abd784c57470f4ab1";
    const char *base_url = "https://ali-weather.showapi.com/area-to-id";
    const char *area = "广州";
    
    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();
    
    if(curl) {
        struct curl_slist *headers = NULL;
        char full_url[512];
        
        // URL编码中文
        char *encoded_area = curl_easy_escape(curl, area, strlen(area));
        snprintf(full_url, sizeof(full_url), "%s?area=%s", base_url, encoded_area);
        curl_free(encoded_area);
        
        printf("========== 天气地区查询工具 ==========\n");
        printf("请求URL: %s\n", full_url);
        printf("认证方式: APPCODE\n");
        printf("======================================\n\n");
        
        // 添加APPCODE认证头
        char auth_header[256];
        snprintf(auth_header, sizeof(auth_header), "Authorization: APPCODE %s", appcode);
        headers = curl_slist_append(headers, auth_header);
        headers = curl_slist_append(headers, "Content-Type: application/json");
        
        // 设置请求参数
        curl_easy_setopt(curl, CURLOPT_URL, full_url);
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        
        printf("正在发送请求...\n\n");
        
        // 执行请求
        res = curl_easy_perform(curl);
        
        // 获取HTTP状态码
        long http_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        
        // 检查结果
        if(res != CURLE_OK) {
            fprintf(stderr, "❌ 请求失败: %s\n", curl_easy_strerror(res));
        } else {
            printf("========== 响应结果 ==========\n");
            printf("HTTP状态码: %ld\n", http_code);
            
            if(http_code == 200) {
                printf("✅ 请求成功！\n\n");
            } else {
                printf("⚠️ 状态码异常\n\n");
            }
            printf("返回数据:\n%s\n", response);
            printf("==============================\n");
        }
        
        // 清理资源
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
    }
    
    curl_global_cleanup();
    return 0;
}
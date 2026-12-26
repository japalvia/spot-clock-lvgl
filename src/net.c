#include "net.h"

#include <curl/curl.h>
#include <cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SPOT_PRICE_URL "https://api.porssisahko.net/v2/latest-prices.json"
#define NET_TIMEOUT_S 15L

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} mem_buf_t;

static size_t write_cb(void *contents, size_t size, size_t nmemb, void *userp)
{
    size_t add = size * nmemb;
    mem_buf_t *buf = (mem_buf_t *)userp;
    if (buf->len + add + 1 > buf->cap) {
        size_t newcap = buf->cap ? buf->cap * 2 : 4096;
        while (newcap < buf->len + add + 1)
            newcap *= 2;
        char *nd = realloc(buf->data, newcap);
        if (!nd)
            return 0; /* abort transfer */
        buf->data = nd;
        buf->cap = newcap;
    }
    memcpy(buf->data + buf->len, contents, add);
    buf->len += add;
    buf->data[buf->len] = '\0';
    return add;
}

static bool s_curl_inited;

void net_init(void)
{
    if (!s_curl_inited) {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        s_curl_inited = true;
    }
}

bool net_fetch_latest_prices(price_slot_t **out_slots, int *out_count)
{
    if (!out_slots || !out_count)
        return false;

    mem_buf_t buf = {0};
    CURL *curl = curl_easy_init();
    if (!curl)
        return false;

    curl_easy_setopt(curl, CURLOPT_URL, SPOT_PRICE_URL);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, NET_TIMEOUT_S);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "spot-clock-lvgl/1.0");

    bool ok = false;
    if (curl_easy_perform(curl) == CURLE_OK) {
        long http = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http);
        if (http == 200 && buf.data) {
            cJSON *root = cJSON_Parse(buf.data);
            if (root) {
                cJSON *prices = cJSON_GetObjectItemCaseSensitive(root, "prices");
                if (cJSON_IsArray(prices)) {
                    int n = cJSON_GetArraySize(prices);
                    price_slot_t *slots = calloc((size_t)n, sizeof(price_slot_t));
                    if (slots) {
                        int filled = 0;
                        cJSON *item = NULL;
                        cJSON_ArrayForEach(item, prices)
                        {
                            cJSON *price = cJSON_GetObjectItemCaseSensitive(item, "price");
                            cJSON *start = cJSON_GetObjectItemCaseSensitive(item, "startDate");
                            cJSON *end = cJSON_GetObjectItemCaseSensitive(item, "endDate");
                            if (!cJSON_IsNumber(price) || !cJSON_IsString(start) ||
                                !cJSON_IsString(end))
                                continue;
                            int64_t s = 0, e = 0;
                            if (!prices_parse_rfc3339(start->valuestring, &s) ||
                                !prices_parse_rfc3339(end->valuestring, &e))
                                continue;
                            slots[filled].price = price->valuedouble;
                            slots[filled].starts_at = s;
                            slots[filled].ends_at = e;
                            filled++;
                        }
                        if (filled > 0) {
                            *out_slots = slots;
                            *out_count = filled;
                            ok = true;
                        } else {
                            free(slots);
                        }
                    }
                }
                cJSON_Delete(root);
            }
        }
    }

    curl_easy_cleanup(curl);
    free(buf.data);
    return ok;
}
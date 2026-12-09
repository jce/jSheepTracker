#include "net.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "secret.h"

static const char *TAG = "net";
static SemaphoreHandle_t s_connected;
static bool s_net_active = false;

static void event_handler(void *arg, esp_event_base_t base,
                          int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_net_active)
        {
            ESP_LOGW(TAG, "disconnect, opnieuw verbinden");
            esp_wifi_connect();
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "got IP: " IPSTR, IP2STR(&e->ip_info.ip));
        xSemaphoreGive(s_connected);
    }
}

void net_init(void)
{
    s_connected = xSemaphoreCreateBinary();
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler, NULL);

    wifi_config_t w = { .sta = { .ssid = SSID, .password = WIFIPW } };
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &w);
    esp_wifi_start();
    // veldinstelling; minder piekstroom dan default modem-sleep
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
}

void net_wifi_on(void)
{
    s_net_active = true;
    esp_wifi_start();
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
}

void net_wifi_off(void)
{
    s_net_active = false;
    esp_wifi_stop();              // verbinding weg, stroom terug naar slaapniveau
}

esp_err_t net_send_batch(const char *json)
{
    // 1. wacht op IP (first-time connect duurt ~1-3 s)
    if (xSemaphoreTake(s_connected, pdMS_TO_TICKS(15000)) != pdTRUE) {
        ESP_LOGE(TAG, "geen IP gekregen");
        return ESP_ERR_TIMEOUT;
    }

    // 2. POST de batch
    esp_http_client_config_t c = {
        .host = SVRIP,
        .port = SVRPORT,
        .path = "/ingest",
        .timeout_ms = 10000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&c);
    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, json, strlen(json));

    esp_err_t err = esp_http_client_perform(client);
    int status = 0;
    if (err == ESP_OK) {
        status = esp_http_client_get_status_code(client);
        // 3. lees antwoord (server_time) voor de drift-log
        char resp[256] = "";
        int len = esp_http_client_read(client, resp, sizeof(resp) - 1);
        if (len > 0) { resp[len] = 0; ESP_LOGI(TAG, "antwoord: %s", resp); }
    }
    esp_http_client_cleanup(client);

    if (err == ESP_OK && status == 200) {
        ESP_LOGI(TAG, "POST ok (200)");
        return ESP_OK;
    }
    ESP_LOGE(TAG, "POST faalde: err=%d status=%d", err, status);
    return ESP_FAIL;
}
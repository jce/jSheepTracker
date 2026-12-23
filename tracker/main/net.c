#include "net.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "nvs_flash.h"
#include "led.h"
#include "config.h"
#include "string.h"
#include "esp_app_desc.h"

static const char *TAG = "net";
static SemaphoreHandle_t s_connected;
static bool s_net_active = false;

static void sntp_event_cb(struct timeval*);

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

    wifi_init_config_t wic = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&wic);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler, NULL);

    wifi_config_t w = {0};
    memcpy(w.sta.ssid, cfg()->ssid, strnlen(cfg()->ssid, sizeof(w.sta.ssid)));
    memcpy(w.sta.password, cfg()->pass, strnlen(cfg()->pass, sizeof(w.sta.password)));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    esp_wifi_set_config(WIFI_IF_STA, &w);
    //esp_wifi_start();
    //esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    net_wifi_on(); // Need NTP at startup - And LED on while wifi is active.
    net_wifi_off();
}

void ntp_init(void)
{
    // Get NTP time from the net.
    ESP_LOGI("ntp", "Initializing SNTP");
    static char s_ntp_ip[40];
    strlcpy(s_ntp_ip, cfg()->ntp, sizeof(s_ntp_ip));   // fallback-default

    esp_sntp_config_t config = {0};
    config.start = true;                        // start SNTP service explicitly (after connecting)
    config.server_from_dhcp = true;             // accept NTP offers from DHCP server, if any (need to enable *before* connecting)
    config.renew_servers_after_new_IP = true;   // let esp-netif update configured SNTP server(s) after receiving DHCP lease
    config.index_of_first_server = 1;           // updates from server num 1, leaving server 0 (from DHCP) intact
    config.ip_event_to_renew = IP_EVENT_STA_GOT_IP;
    //config.sync_cb = time_sync_notification_cb; // only if we need the notification function
    config.num_of_servers = 1;                   ///< number of preconfigured NTP servers
    config.servers[0] = s_ntp_ip;
    config.sync_cb = sntp_event_cb;
    /*esp_err_t e = */ esp_netif_sntp_init(&config);
    net_time_sync();
}

static void sntp_event_cb(struct timeval *tv)
{
    struct tm tm;
    gmtime_r(&tv->tv_sec, &tm);
    ESP_LOGI("ntp", "sync completed: %d-%d-%d %d:%02d:%02d",
            tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
            tm.tm_hour, tm.tm_min, tm.tm_sec);
}

void net_deinit()
{
    esp_netif_sntp_deinit();
    // TODO: Tear down wifi interface.
}

bool net_wifi_on(void)
{
    set_led(0, 0, 8);
    esp_wifi_start();
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    if (xSemaphoreTake(s_connected, pdMS_TO_TICKS(15000)) != pdTRUE) {
        ESP_LOGE(TAG, "geen IP gekregen");
        esp_wifi_stop();
        return false;
    }
    ntp_init();
    s_net_active = true;
    return true;
}

void net_wifi_off(void)
{
    s_net_active = false;
    esp_netif_sntp_deinit();
    esp_wifi_stop();              // verbinding weg, stroom terug naar slaapniveau
    set_led( 0, 0, 0);
}

// Helper function to avoid including an entire json library. Get one field string value.
static bool json_field(const char *input, const char *name, char *field, size_t n)
{
    char pat[24];
    snprintf(pat, sizeof(pat), "\"%s\":", name);

    const char *p = strstr(input, pat);
    if (!p) return false;
    p += strlen(pat);

    while (*p == ' ' || *p == '\t') p++;    // Skips space(s)
    if (*p != '"') return false;
    p++;
;
    const char *q = strchr(p, '"'); // Breaks on escaped quotes
    if (!q) return false;

    size_t len = q - p;
    if (len == 0 || len >= n) return false;

    memcpy(field, p, len);
    field[len] = '\0';
    return true;
}

esp_err_t net_send_batch(const char *json, char *newfw, size_t newfwlen)
{
    esp_http_client_config_t c = {
        .host = cfg()->url,
        .port = cfg()->port,
        .path = "/ingest",
        .timeout_ms = 10000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&c);
    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, json, strlen(json));
    int status = 0;

    //esp_err_t err = esp_http_client_perform(client);
    esp_err_t err = esp_http_client_open(client, strlen(json)); // Open + send headers
    if (err == ESP_OK)
    {
        int w = esp_http_client_write(client, json, strlen(json)); // Send body.
        if (w == strlen(json))
        {
            int total = esp_http_client_fetch_headers(client);  // Read answer headers
            ESP_LOGD(TAG, "reply: %d bytes underway", total);
            status = esp_http_client_get_status_code(client);
            char resp[256];
            int len = esp_http_client_read(client, resp, sizeof(resp)-1);
            if (len > 0)
            {
                resp[len] = 0;
                //ESP_LOGI(TAG, "Reply: %s", resp);
                json_field(resp, "fw", newfw, newfwlen);
                const esp_app_desc_t *app = esp_app_get_description();
                ESP_LOGI(TAG, "latest firmware is %s , mine is %s", newfw, app->version);
            }
        }

    }
    esp_http_client_cleanup(client);
    if (err == ESP_OK && status == 200) 
    {
        ESP_LOGI(TAG, "POST ok (200)");
        return ESP_OK;
    }
    ESP_LOGE(TAG, "POST faalde: err=%d status=%d", err, status);
    return ESP_FAIL;
}

static void print_servers(void)
{
    ESP_LOGI(TAG, "List of configured NTP servers:");

    for (uint8_t i = 0; i < SNTP_MAX_SERVERS; ++i){
        if (esp_sntp_getservername(i)){
            ESP_LOGI(TAG, "server %d: %s", i, esp_sntp_getservername(i));
        } else {
            // we have either IPv4 or IPv6 address, let's print it
            char buff[INET6_ADDRSTRLEN];
            ip_addr_t const *ip = esp_sntp_getserver(i);
            if (ipaddr_ntoa_r(ip, buff, INET6_ADDRSTRLEN) != NULL)
                ESP_LOGI(TAG, "server %d: %s", i, buff);
        }
    }
}

void net_time_sync(void)
{
    time_t now = 0;
    struct tm timeinfo = {0};
    int retry = 0;
    bool success = false;
    const int retry_count = 15;
    //esp_netif_sntp_start();
    while (++retry < retry_count) 
    {
        esp_err_t e = esp_netif_sntp_sync_wait(2000 / portTICK_PERIOD_MS) == ESP_ERR_TIMEOUT;
        if (e == ESP_ERR_TIMEOUT)
        {
            ESP_LOGI("ntp", "Waiting for system time to be set... (%d/%d)", retry, retry_count);  
            continue;
        }
        else // e != ESP_ERR_TIMEOUT
            success = true; 
    }
    if (!success)
        ESP_LOGW("ntp", "Time sync failed.");
    time(&now);
    gmtime_r(&now, &timeinfo);
    // Somehow this does not work, we do not get a proper time even though sync_wait returned non-timeout.
    //ESP_LOGI("ntp", "got time: %d-%d-%d %d:%02d:%02d (%lld)",timeinfo.tm_mday , timeinfo.tm_mon+1, timeinfo.tm_year+1900, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec, (long long) now);
    print_servers();
}
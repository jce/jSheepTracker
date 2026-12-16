#include "config.h"
#include "nvs.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "cfg";
#define CFG_NS "cfg"

static cfg_t g_cfg;

typedef struct {
    const char *key;
    char       *dst;
    size_t      cap;
} cfg_map_t;

static cfg_map_t s_map[] = {
    { "wifi_ssid",  g_cfg.ssid, sizeof(g_cfg.ssid) },
    { "wifi_pass",  g_cfg.pass, sizeof(g_cfg.pass) },
    { "server_url", g_cfg.url,  sizeof(g_cfg.url)  },
    { "dev_name",   g_cfg.name, sizeof(g_cfg.name) },
    { "server_ntp", g_cfg.ntp,  sizeof(g_cfg.ntp)  },
};
#define MAP_N (sizeof(s_map) / sizeof(s_map[0]))

const cfg_t *cfg(void) { return &g_cfg; }

bool cfg_load(void)
{
    memset(&g_cfg, 0, sizeof(g_cfg));
    strncpy(g_cfg.name, "lab", sizeof(g_cfg.name));

    nvs_handle_t h;
    esp_err_t err = nvs_open(CFG_NS, NVS_READONLY, &h);
    if (err != ESP_OK) {
        /* Verse/gewiste chip: geen cfg-namespace. Niet crashen, wel melden. */
        ESP_LOGE(TAG, "nvs_open('%s'): %s -- draai provisioning (CSV -> parttool)",
                 CFG_NS, esp_err_to_name(err));
        return false;
    }

    g_cfg.port = 80;
    uint16_t port = 0;
    if (nvs_get_u16(h, "server_port", &port) == ESP_OK)
    {
        g_cfg.port = port;
        ESP_LOGI(TAG, "server_port = %u", (unsigned)g_cfg.port);
    }
    else 
    {
        ESP_LOGW(TAG, "'server_port' niet in NVS -> default (%u) wordt gebruikt", g_cfg.port);
    }

    for (size_t i = 0; i < MAP_N; ++i) {
        size_t len = s_map[i].cap;
        if (nvs_get_str(h, s_map[i].key, s_map[i].dst, &len) == ESP_OK)
            ESP_LOGI(TAG, "%s = '%s'", s_map[i].key, s_map[i].dst);
        else
            ESP_LOGW(TAG, "'%s' niet in NVS -> leeg", s_map[i].key);
    }

    g_cfg.enable_ota = 1;
    uint8_t e_ota = 1;
    if (nvs_get_u8(h, "enable_ota", &e_ota) == ESP_OK)
    {
        g_cfg.enable_ota = e_ota;
        ESP_LOGI(TAG, "enable_ota = %u", (unsigned)g_cfg.enable_ota);
    }
    else 
    {
        ESP_LOGW(TAG, "'enable_ota' niet in NVS -> default (%u) wordt gebruikt", g_cfg.enable_ota);
    }

    nvs_close(h);
    return g_cfg.ssid[0] != '\0';   /* zonder ssid is de config feitelijk nutteloos */
}
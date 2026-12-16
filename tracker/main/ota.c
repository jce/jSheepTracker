#include "esp_https_ota.h"
#include "ota.h"
#include "esp_log.h"
#include "config.h"
/*
Voor download en update in 1 klap:
esp_err_t esp_https_ota(const esp_https_ota_config_t *cfg);
*/

static const char *TAG = "ota";

/* Event handler for catching system events */
static void event_handler(void* arg, esp_event_base_t event_base,
                        int32_t event_id, void* event_data)
{
    if (event_base == ESP_HTTPS_OTA_EVENT) {
        switch (event_id) {
            case ESP_HTTPS_OTA_START:
                ESP_LOGI(TAG, "OTA started");
                break;
            case ESP_HTTPS_OTA_CONNECTED:
                ESP_LOGI(TAG, "Connected to server");
                break;
            case ESP_HTTPS_OTA_GET_IMG_DESC:
                ESP_LOGI(TAG, "Reading Image Description");
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_ID:
                ESP_LOGI(TAG, "Verifying chip id of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_REVISION:
                ESP_LOGI(TAG, "Verifying chip revision of new image: %d", *(uint16_t *)event_data);
                break;
            case ESP_HTTPS_OTA_DECRYPT_CB:
                ESP_LOGI(TAG, "Callback to decrypt function");
                break;
            case ESP_HTTPS_OTA_WRITE_FLASH:
                ESP_LOGD(TAG, "Writing to flash: %d written", *(int *)event_data);
                break;
            case ESP_HTTPS_OTA_UPDATE_BOOT_PARTITION:
                ESP_LOGI(TAG, "Boot partition updated. Next Partition: %d", *(esp_partition_subtype_t *)event_data);
                break;
            case ESP_HTTPS_OTA_FINISH:
                ESP_LOGI(TAG, "OTA finish");
                break;
            case ESP_HTTPS_OTA_ABORT:
                ESP_LOGI(TAG, "OTA abort");
                break;
        }
    }
}

void ota_register_event_callbacks(void)
{
    esp_event_handler_register(ESP_HTTPS_OTA_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL);
}

void ota_update(const char* newfw)
{
    if (newfw[0] == 0)
    {
        ESP_LOGI(TAG, "No new firmware information.");
        return;
    }
    const esp_app_desc_t *app = esp_app_get_description();
    if (strcmp(app->version, newfw) == 0)
    {
        ESP_LOGI(TAG, "current firmware (%s) is up to date.", app->version);
        return;
    }
    if (! cfg()->enable_ota)
    {
        ESP_LOGW(TAG, "OTA firmware updates are disabled. Not applying update.");
        return;
    }

    char url[CFG_MAX_URL+32];
    snprintf(url, sizeof(url), "http://%s:%u/fw/update.bin", cfg()->url, cfg()->port);

    esp_http_client_config_t http_cfg = {.url = url, .timeout_ms = 30000,};
    esp_https_ota_handle_t h = {0};
    esp_https_ota_config_t cfg = {.http_config = &http_cfg};
    esp_https_ota_begin(&cfg, &h);

    esp_app_desc_t info;
    esp_err_t rv = esp_https_ota_get_img_desc(h, &info);
    if (rv != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_https_ota_get_img_desc returned an error");
        esp_https_ota_abort(h);
        return;
    }
    if (strcmp(info.version, newfw) != 0) 
    {
        ESP_LOGE(TAG, "image '%s' != beloofd '%s' — afbreken", info.version, newfw);
        esp_https_ota_abort(h);
        /* rapporteren, geen flash, bordje draait door */
    }
    while (esp_https_ota_perform(h) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) { /* brokje voor brokje */ }
    if (esp_https_ota_is_complete_data_received(h)) 
    {
        esp_https_ota_finish(h);       /* verifieert checksum, zet boot-partitie */
        esp_restart();
    }
    else
    {
        ESP_LOGE(TAG, "Firmware update failed.");
        esp_https_ota_abort(h);
    }
}



#include <stdio.h>
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "led_strip.h"
#include "led_strip_types.h"
#include "sdkconfig.h"
#include "soc/clk_tree_defs.h"
#include "led.h"
#include "freertos/event_groups.h"
#include "esp_sleep.h"
#include "vbat.h"
#include "esp_timer.h"
#include "net.h"
#include "nvs_flash.h"
#include "data.h"
#include <inttypes.h>
#include "i2c.h"
#include "config.h"
#include "esp_app_desc.h"
#include "ota.h"
#include "esp_ota_ops.h"

#define LOW_BATTERY_MV  3050
#define POST_TIME_S     900
//#define DEBUG

//static EventGroupHandle_t sync_ev;
//static TaskHandle_t h_transfer;
//#define EVT_MEAS_DONE   (1 << 0)
//#define EVT_TX_DONE     (1 << 1)
//#define EVT_SLEEP_OK    (EVT_MEAS_DONE | EVT_TX_DONE)
static QueueHandle_t s_send_q;
static _Atomic bool post_task_active = false;
void send_task(void*);

void measure(void)
{
    meas_data_s d = {0};
    struct timeval tv;
    gettimeofday(&tv, NULL);
    d.tv = (uint64_t) tv.tv_sec * 1000000 + tv.tv_usec;
    get_vbat_mv(&d);
    i2c_read(&d);
    data_add(&d);
    if (d.ubat <= LOW_BATTERY_MV)
    {
        ESP_LOGE("main", "Battery low, shutting down.");
        set_led(0,0,0);
        esp_deep_sleep_start();
    }
}

void app_main(void)
{
    nvs_flash_init();
    cfg_load();
    ota_register_event_callbacks();
    configure_led(); 
    vbat_init();
    i2c_init_peripherals();
    s_send_q = xQueueCreate(4, sizeof(uint8_t));
    xTaskCreate(send_task, "send", 8192, NULL, 4, NULL);
    net_init();

    int count = 0;
    int64_t next = esp_timer_get_time();
    while (1) 
    {
        measure();
        count++;
        if (count >= POST_TIME_S)
        {
            count = 0;
            uint8_t msg = 1;
            post_task_active = true;
            ESP_LOGI("main", "sending event to send_task thread");
            xQueueSend(s_send_q, &msg, 0);
        }
        next += 1000000;
        int64_t remaining = next - esp_timer_get_time();
        if (remaining > 0)
        {
#ifdef DEBUG
            vTaskDelay(remaining / 1000 / portTICK_PERIOD_MS);
#else
            if (post_task_active)
                vTaskDelay(remaining / 1000 / portTICK_PERIOD_MS);
            else
            {
               esp_sleep_enable_timer_wakeup(remaining);  /* µs! */
            /*esp_err_t err =*/ esp_light_sleep_start();
            //vTaskStepTick(pdMS_TO_TICKS(sleeptime));
            //ESP_LOGI("main", "wake: t=%lld, err=%d, cause=%d", esp_timer_get_time(), err, esp_sleep_get_wakeup_cause());
            }
#endif
        }
    }
    net_deinit();
    vbat_deinit();
}

bool get_json_record(char *record, size_t reclen, uint32_t num)
{
    meas_data_s d;
    bool rv = data_peek(&d, num);
    if (!rv)
        return false;
    snprintf(record, reclen, "{\"t\":%" PRId64 ", \"magx\":%d, \"magy\":%d, \"magz\":%d, \"accx\":%d, \"accy\":%d, \"accz\":%d, \"rotx\":%d, \"roty\":%d, \"rotz\":%d, \"vbat\":%d, \"adcbat\":%d, \"temp\":%d}",
             d.tv, 
             d.mag_x, d.mag_y, d.mag_z,
             d.acc_x, d.acc_y, d.acc_z,
             d.rot_x, d.rot_y, d.rot_z,
             d.ubat, d.adc_bat,
             d.temp);
    return true;
}

void send_task(void *arg)
{
    while(1)
    {
        uint8_t msg;
        ESP_LOGI("send", "waiting for event");
        if (xQueueReceive(s_send_q, &msg, portMAX_DELAY) != pdTRUE)
            continue;
        ESP_LOGI("send", "send task called, enabling wifi");
        if (!net_wifi_on())
            continue;
        bool have_one = false;
        size_t num = 0, len = 0;    // Num is num of records in json, len is num of chars in json.
        char json[4096];
        char record[512];
        #define NEWFWLEN 128
        char newfw[NEWFWLEN] = {0};
        while(data_size() > 0)
        {
            const esp_app_desc_t *app = esp_app_get_description();
            len += snprintf(json, sizeof(json), "{\"sheep\":\"%s\",\"fw\":\"%s\",\"records\":[", cfg()->name, app->version);
            while (get_json_record(record, sizeof(record), num) && strlen(record) + len + 4 <= sizeof(json))
            {
                if (have_one)
                    len += snprintf(json+len, sizeof(json)-len, ",");
                have_one = true;
                len += snprintf(json+len, sizeof(json) - len, "%s", record);
                num++;
            }
            len += snprintf(json+len, sizeof(json) - len, "]}");
            esp_err_t r = net_send_batch(json, newfw, NEWFWLEN);
            ESP_LOGI("send", "POST %s", r == ESP_OK ? "ok" : "failed");
            if (r != ESP_OK)
                break;
            data_pop_front(num);  // Erasing one record erases record[0]
            num = 0;
            len = 0;
            have_one = false;

            const esp_partition_t *running = esp_ota_get_running_partition();
            esp_ota_img_states_t state;
            if (esp_ota_get_state_partition(running, &state) == ESP_OK)
                if (state == ESP_OTA_IMG_PENDING_VERIFY)
                {
                    esp_ota_mark_app_valid_cancel_rollback();
                    ESP_LOGI("ota", "New firmware verified for bootloader.");
                }
        }

        ota_update(newfw);

        net_wifi_off();
        post_task_active = false;
    }
}


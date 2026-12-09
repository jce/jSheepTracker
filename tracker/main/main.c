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

#define DEBUG

//static EventGroupHandle_t sync_ev;
//static TaskHandle_t h_transfer;
//#define EVT_MEAS_DONE   (1 << 0)
//#define EVT_TX_DONE     (1 << 1)
//#define EVT_SLEEP_OK    (EVT_MEAS_DONE | EVT_TX_DONE)
static QueueHandle_t s_send_q;
void send_task(void*);

#define DATA_LEN (2 * 60 * 60) // Data length is 2 hours
static struct meas_data_s 
{
    uint16_t mag_x, mag_y, mag_z;
    uint16_t acc_x, acc_y, acc_z;
    uint16_t rot_x, rot_y, rot_z;
    uint16_t ubat;    
} data[DATA_LEN] = {0};
int32_t data_write = 0, data_read = 0;

void add_data(const struct meas_data_s *d)
{
    data[data_write] = *d;
    data_write++;
    if (data_write >= DATA_LEN)
        data_write = 0;
    // Increase the read pointer if applicable. This way the circular buffer contains always
    // the most recent data.
    if (data_write == data_read)
    {
        data_read++;
        if (data_read >= DATA_LEN)
            data_read = 0;
    }
}

void measure(void)
{
    struct meas_data_s d = {0};
    d.ubat = get_vbat_mv();
    add_data(&d);
}

void app_main(void)
{
    nvs_flash_init();
    configure_led(); 
    vbat_init();
    s_send_q = xQueueCreate(4, sizeof(uint8_t));
    xTaskCreate(send_task, "send", 4096, NULL, 4, NULL);
    net_init();

    int count = 0;
    while (1) 
    {
        //ESP_LOGI("main", "Blinking led");
        //ESP_LOGI("main", "loop: t=%lld", esp_timer_get_time());
        //blink_led(10, 0, 8, 0);
        measure();
        
        if (count >= 9)
        {
            count = 0;
            uint8_t msg = 1;
            ESP_LOGI("main", "sending event to send_task thread");
            xQueueSend(s_send_q, &msg, 0);
        }
        count++;

#ifdef DEBUG
        vTaskDelay((1000-10) / portTICK_PERIOD_MS);
#else
        int sleeptime = 990ULL * 1000;
        esp_sleep_enable_timer_wakeup(sleeptime);  /* µs! */
        /*esp_err_t err =*/ esp_light_sleep_start();
        //ESP_LOGI("main", "wake: t=%lld, err=%d, cause=%d", esp_timer_get_time(), err, esp_sleep_get_wakeup_cause());
#endif
        //vTaskStepTick(pdMS_TO_TICKS(sleeptime));
    }

    net_deinit();
    vbat_deinit();
}

void send_task(void *arg)
{
    while(1)
    {
        uint8_t msg;
        ESP_LOGI("send", "waiting for event");
        if (xQueueReceive(s_send_q, &msg, portMAX_DELAY) != pdTRUE)
            continue;
        set_led(0, 0, 8);
        ESP_LOGI("send", "send task called, enabling wifi");
        net_wifi_on();

        net_time_sync();

        char json[512];
        snprintf(json, sizeof(json), 
                        "{\"sheep\":\"%s\",\"records\":[{\"t_us\":%lld,\"vbat_mv\":%ld}]}",
                        "Test", (long long)esp_timer_get_time(), get_vbat_mv());
        esp_err_t r = net_send_batch(json);
        ESP_LOGI("send", "POST %s", r == ESP_OK ? "ok" : "gefaald");

        set_led( 0, 0, 0);
        net_wifi_off();
    }
}


#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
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

#define DEBUG

//static EventGroupHandle_t sync_ev;
//static TaskHandle_t h_transfer;
//#define EVT_MEAS_DONE   (1 << 0)
//#define EVT_TX_DONE     (1 << 1)
//#define EVT_SLEEP_OK    (EVT_MEAS_DONE | EVT_TX_DONE)

#define DATA_LEN (2 * 60 * 60) // Data length is 2 hours
static struct meas_data_s 
{
    uint16_t mag_x;
    uint16_t mag_y;
    uint16_t mag_z;
    uint16_t acc_x;
    uint16_t acc_y;
    uint16_t acc_z;
    uint16_t rot_x;
    uint16_t rot_y;
    uint16_t rot_z;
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
    configure_led();
    vbat_init();

    while (1) 
    {
        ESP_LOGI("main", "Blinking led");
        ESP_LOGI("main", "loop: t=%lld", esp_timer_get_time());
        blink_led(10, 0, 8, 0);
        measure();

        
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

    vbat_deinit();
}



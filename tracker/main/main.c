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
#include "secret.h"

#define DEBUG

//static EventGroupHandle_t sync_ev;
//static TaskHandle_t h_transfer;
//#define EVT_MEAS_DONE   (1 << 0)
//#define EVT_TX_DONE     (1 << 1)
//#define EVT_SLEEP_OK    (EVT_MEAS_DONE | EVT_TX_DONE)
static QueueHandle_t s_send_q;
void send_task(void*);



void measure(void)
{
    meas_data_s d = {0};
    struct timeval tv;
    gettimeofday(&tv, NULL);
    d.tv = (uint64_t) tv.tv_sec * 1000000 + tv.tv_usec;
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

        count++;
        if (count >= 10)
        {
            count = 0;
            uint8_t msg = 1;
            ESP_LOGI("main", "sending event to send_task thread");
            xQueueSend(s_send_q, &msg, 0);
        }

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

bool get_json_record(char *record, size_t reclen)
{
    meas_data_s d;
    bool rv = get_data(&d);
    if (!rv)
        return false;
    snprintf(record, reclen, "{\"t\":%lld, \"magx\":%d, \"magy\":%d, \"magz\":%d, \"accx\":%d, \"accy\":%d, \"accz\":%d, \"rotx\":%d, \"roty\":%d, \"rotz\":%d, \"vbat\":%d, \"uselessdata\":\"asdfasfasfhashdfkahskdhfkashdkfhaklsdhfkahsdklfhalksjdhflkjahsdlkjfhlkajsdhflkjashdlkjfhaklsjdhflkjashdkjfalksjhdfkashdlkfjhaslkjdhflkajshdfkjahsdkjfhalskjdhflkasjhflkajshdflkjahsdlkfjhaslkdjfhalskjdhflaksjdhflkasjdhflkasjhflkasjhdflkasjhdflkasjhdflkajshdflkasjhdflkajshdflkasjhdf\"}",
             d.tv, 
             d.mag_x, d.mag_y, d.mag_z,
             d.acc_x, d.acc_y, d.acc_z,
             d.rot_x, d.rot_y, d.rot_z,
             d.ubat);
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
        set_led(0, 0, 8);
        ESP_LOGI("send", "send task called, enabling wifi");
        net_wifi_on();

        net_time_sync();

        char json[1024];
        char record[512];
        bool have_head = false;
        bool have_one = false;
        size_t len = 0;
        while (get_json_record(record, sizeof(record)))
        {
            if (len + strlen(record) > sizeof(json) - 3)
            {
                // json is full (this new record wont fit), send it.
                snprintf(json+len, sizeof(json)-len, "]}");
                esp_err_t r = ESP_FAIL;
                //for (int i = 0; i < 3 && r != ESP_OK; i++) 
                //{    
                    r = net_send_batch(json);    
                //    if (r != ESP_OK) 
                //        vTaskDelay(pdMS_TO_TICKS(1000 << i));  // 1s, 2s, 4s
                //}
                ESP_LOGI("send1", "POST %s", r == ESP_OK ? "ok" : "failed");
                have_head = false;
                have_one = false;
                len = 0;
            }

            if (!have_head)
            {
                have_head = true;
                len += snprintf(json, sizeof(json), "{\"sheep\":\"%s\",\"records\":[", SHEEPID);
            }

            if (have_one)
            {
                len += snprintf(json+len, sizeof(json)-len, ",");
            }
            
            len += snprintf(json+len, sizeof(json)-len, "%s", record);
            have_one = true;
        }
        if (len)
        {
            snprintf(json+len, sizeof(json)-len, "]}");
            esp_err_t r = ESP_FAIL;
            //for (int i = 0; i < 3 && r != ESP_OK; i++) 
            //{    
                r = net_send_batch(json);    
            //    if (r != ESP_OK) 
            //        vTaskDelay(pdMS_TO_TICKS(1000 << i));  // 1s, 2s, 4s
            //}
            ESP_LOGI("send2", "POST %s", r == ESP_OK ? "ok" : "failed");           
        }

        set_led( 0, 0, 0);
        net_wifi_off();
    }
}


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


void app_main(void)
{
    configure_led();

    while (1) 
    {
        ESP_LOGI("main", "Blinking led");
        blink_led(10, 0, 8, 0);
        vTaskDelay((1000-10) / portTICK_PERIOD_MS);
    }
}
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

const char *TAG = "led";

/* Use project configuration menu (idf.py menuconfig) to choose the GPIO to blink,
   or you can edit the following line and set a number here.
*/
#define BLINK_GPIO 8

led_strip_handle_t led_strip;

void blink_led(uint32_t time, uint8_t r, uint8_t g, uint8_t b)
{
    set_led(r, g, b);
    vTaskDelay(time / portTICK_PERIOD_MS);
    set_led(0,0,0);
}

void set_led(uint8_t r, uint8_t g, uint8_t b)
{
    /* If the addressable LED is enabled */
    if (r || g || b) {
        /* Set the LED pixel using RGB from 0 (0%) to 255 (100%) for each color */
        led_strip_set_pixel(led_strip, 0, r, g, b);
        /* Refresh the strip to send data */
        led_strip_refresh(led_strip);
    } else {
        /* Set all LED off to clear all pixels */
        led_strip_clear(led_strip);
    }
}

void configure_led(void)
{
    ESP_LOGI(TAG, "LED configured");
    /* LED strip initialization with the GPIO and pixels number*/
    led_strip_config_t strip_config = {
        .strip_gpio_num = BLINK_GPIO,
        .max_leds = 1, // at least one LED on board
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .timings = { .t0h_ns = 300, .t1h_ns = 900, .t0l_ns = 900, .t1l_ns = 300, .reset_us = 125000 },
        .flags = {.invert_out = false},
    };
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .mem_block_symbols = 0,
        .flags = {.with_dma = false },
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    /* Set all LED off to clear all pixels */
    led_strip_set_pixel(led_strip, 0, 0, 0, 0);
    led_strip_clear(led_strip);
}
idf_component_register(SRCS "config.c" "i2c.c" "main.c" "led.c" "vbat.c" "net.c" "data.c" "ota.c"
                    REQUIRES nvs_flash esp_wifi esp_netif esp_https_ota bootloader_support esp_adc esp_driver_gpio esp_driver_i2c esp_timer app_update
                    INCLUDE_DIRS ".")

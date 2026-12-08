#ifndef HAVE_LED_H
#define HAVE_LED_H

#include <stdint.h>

#define CONFIG_BLINK_LED_STRIP_BACKEND_RMT true
#define CONFIG_BLINK_LED_STRIP true
#define CONFIG_BLINK_PERIOD 1000

void blink_led(uint32_t time, uint8_t r, uint8_t g, uint8_t b);
void set_led(uint8_t r,uint8_t g, uint8_t b);
void configure_led(void);

#endif // HAVE_LED_H
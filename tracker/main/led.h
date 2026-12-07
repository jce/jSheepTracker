#ifndef HAVE_LED_H
#define HAVE_LED_H

#define CONFIG_BLINK_LED_STRIP_BACKEND_RMT true
#define CONFIG_BLINK_LED_STRIP true
#define CONFIG_BLINK_PERIOD 1000

void blink_led(void);
void configure_led(void);

extern const char *TAG;
extern uint8_t s_led_state;
extern led_strip_handle_t led_strip;

#endif // HAVE_LED_H
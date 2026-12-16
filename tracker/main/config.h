#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CFG_MAX_SSID    32
#define CFG_MAX_PASS    64
#define CFG_MAX_URL     128
#define CFG_MAX_NAME    16
#define CFG_MAX_NTP     128

typedef struct {
    char ssid[CFG_MAX_SSID + 1];
    char pass[CFG_MAX_PASS + 1];
    char url [CFG_MAX_URL  + 1];
    char name[CFG_MAX_NAME + 1];
    char ntp [CFG_MAX_NTP  + 1];
    uint16_t port;
    uint8_t enable_ota;
} cfg_t;

/* Laadt uit NVS namespace "cfg"; ontbrekende keys -> fabrieks-defaults. */
bool cfg_load(void);

/* Live exemplaar (gevuld na cfg_load). */
const cfg_t *cfg(void);
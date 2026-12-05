#pragma once
#include <stdint.h>
#define ESP_OK 0
#define ESP_MAC_WIFI_STA 0
static inline int esp_read_mac(uint8_t* mac, int type) {
    (void)type;
    for (int i = 0; i < 6; ++i)
        mac[i] = i + 1;
    return ESP_OK;
}

#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    uint32_t schema;
    char hostname[33];
    char wifi_ssid[33];
    char wifi_password[64];
    uint8_t salt[16];
    uint8_t digest[32];
    uint8_t admin_set;
    uint8_t dns_enabled;
    uint8_t dns_logging;
} hub_config_t;

esp_err_t config_init(void);
void config_read(hub_config_t *out);
esp_err_t config_save(const hub_config_t *candidate);
bool config_read_wifi_trial(hub_config_t *out);
esp_err_t config_stage_wifi(const hub_config_t *candidate);
esp_err_t config_finish_wifi(bool promote, hub_config_t *applied);
bool config_wifi_rolled_back(void);
esp_err_t config_recovery_key(uint8_t key[10]);
esp_err_t config_reset(void);
bool config_valid_hostname(const char *value);


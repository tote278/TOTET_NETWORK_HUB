#pragma once
#include <stdbool.h>
#include "config_manager.h"
#include "cJSON.h"

esp_err_t wifi_start(const hub_config_t *config, bool trial, void (*policy_changed)(bool enabled, bool logging));
cJSON *wifi_status(void);
cJSON *wifi_scan_results(void);
esp_err_t wifi_request_scan(void);
bool wifi_host_allowed(const char *host);


typedef struct {
    uint32_t address;
    uint32_t mask;
    uint32_t upstream[2];
} wifi_dns_network_t;

bool wifi_dns_network(wifi_dns_network_t *network);

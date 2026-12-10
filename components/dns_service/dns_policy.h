#pragma once
#include "dns_service.h"

bool dns_policy_init(bool use_psram);
esp_err_t dns_policy_save_upstreams(const uint32_t addresses[2]);
void dns_policy_load_upstreams(uint32_t addresses[2]);
bool dns_policy_blocks(const char *name);


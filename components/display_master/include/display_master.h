#pragma once
#include "cJSON.h"
#include "display_link.h"
#include "esp_err.h"

esp_err_t display_master_start(void);
cJSON *display_master_status(void);
cJSON *display_master_iot(void);
esp_err_t display_master_queue(uint8_t type,const uint8_t *data,size_t length);

#pragma once
#include "cJSON.h"
#include "display_link.h"
#include "esp_err.h"
#include "iot_link.h"

esp_err_t display_master_start(void);
cJSON *display_master_status(void);
cJSON *display_master_iot(void);
bool display_master_color(uint8_t rgb[3]);
bool display_master_sample(iot_sample_t *sample);
esp_err_t display_master_queue(uint8_t type,const uint8_t *data,size_t length);

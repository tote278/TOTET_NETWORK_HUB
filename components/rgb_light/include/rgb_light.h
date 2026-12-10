#pragma once
#include "cJSON.h"
#include "esp_err.h"
#include "rgb_model.h"

esp_err_t rgb_light_start(void);
esp_err_t rgb_light_request(const rgb_request_t *request);
cJSON *rgb_light_status(void);

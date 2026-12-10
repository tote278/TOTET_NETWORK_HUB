#pragma once
#include "cJSON.h"
#include "esp_err.h"
#include "rgb_model.h"
#include "automation_model.h"

esp_err_t rgb_light_start(void);
esp_err_t rgb_light_request(const rgb_request_t *request);
cJSON *rgb_light_status(void);
esp_err_t automation_request(const automation_rule_t *rule);
cJSON *automation_status(void);

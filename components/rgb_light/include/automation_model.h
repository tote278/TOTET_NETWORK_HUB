#pragma once
#include "rgb_model.h"

enum { AUTO_OFF, AUTO_TEMP_HIGH, AUTO_HUMIDITY_HIGH, AUTO_COLOR_RED, AUTO_STA_DOWN };
typedef struct {
    uint8_t trigger, view;
    uint16_t threshold;
    rgb_request_t rgb;
} automation_rule_t;

typedef struct {
    bool environment_valid, color_valid, color_red, sta_online;
    int16_t temperature;
    uint16_t humidity;
} auto_input_t;

typedef struct {
    bool tracking, latched;
    uint64_t since;
} auto_edge_t;

bool automation_rule_valid(const automation_rule_t *rule);
bool automation_step(const automation_rule_t *rule,auto_edge_t *edge,const auto_input_t *input,uint64_t now);

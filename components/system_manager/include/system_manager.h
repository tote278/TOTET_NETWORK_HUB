#pragma once
#include <stdint.h>
#include "cJSON.h"
void system_start(void);
uint32_t system_uptime(void);
void system_record(const char *event);
cJSON *system_logs(void);
void system_add_metrics(cJSON *root);
void system_schedule_restart(void);


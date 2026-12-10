#pragma once
#include "iot_link.h"

void peripheralsBegin();
void peripheralsTick(uint32_t now);
iot_sample_t peripheralsRead(uint32_t now);
bool peripheralConsole(const char *line, uint32_t now);
bool peripheralsConfigure(const uint8_t *bytes, size_t length, uint32_t now);

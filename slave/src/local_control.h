#pragma once
#include "iot_link.h"
#include "local_command.h"

bool localControlConsole(const char *line);
bool localControlNext(LocalCommand &command);
void localControlReport(const iot_sample_t &sample,const uint8_t *frame);

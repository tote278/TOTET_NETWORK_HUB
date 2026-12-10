#pragma once
#include "iot_link.h"
#include "local_command.h"

using BleCommandSink=bool (*)(const LocalCommand &);
bool localBleStart(uint32_t pin,BleCommandSink sink);
void localBleStop();
bool localBleActive();
void localBleReport(const iot_sample_t &sample);

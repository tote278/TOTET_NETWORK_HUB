#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { CLOCK_NTP_WAIT, CLOCK_NTP_POOL, CLOCK_NTP_FALLBACK } clock_ntp_server_t;

typedef struct {
    uint64_t next_attempt_ms;
    clock_ntp_server_t last_server;
} clock_sync_retry_t;

clock_ntp_server_t clock_sync_next(clock_sync_retry_t *retry,bool online,bool synchronized,uint64_t now_ms);

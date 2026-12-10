#include "clock_sync_retry.h"

clock_ntp_server_t clock_sync_next(clock_sync_retry_t *retry,bool online,bool synchronized,uint64_t now_ms)
{
    if (!online || synchronized || now_ms<retry->next_attempt_ms) return CLOCK_NTP_WAIT;
    retry->last_server=retry->last_server==CLOCK_NTP_POOL ? CLOCK_NTP_FALLBACK : CLOCK_NTP_POOL;
    retry->next_attempt_ms=now_ms+(retry->last_server==CLOCK_NTP_POOL ? 20000 : 60000);
    return retry->last_server;
}

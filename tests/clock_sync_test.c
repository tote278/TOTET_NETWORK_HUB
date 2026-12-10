#include "clock_sync_retry.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    clock_sync_retry_t retry={0};
    assert(clock_sync_next(&retry,false,false,300)==CLOCK_NTP_WAIT);
    assert(clock_sync_next(&retry,true,false,3000)==CLOCK_NTP_POOL);
    assert(clock_sync_next(&retry,true,false,22999)==CLOCK_NTP_WAIT);
    assert(clock_sync_next(&retry,true,false,23000)==CLOCK_NTP_FALLBACK);
    assert(clock_sync_next(&retry,false,false,90000)==CLOCK_NTP_WAIT);
    assert(clock_sync_next(&retry,true,false,90100)==CLOCK_NTP_POOL);
    assert(clock_sync_next(&retry,true,true,110100)==CLOCK_NTP_WAIT);
    assert(clock_sync_next(&retry,true,true,900000)==CLOCK_NTP_WAIT);
    puts("PASS clock sync uses an independent upstream after deadline and keeps valid time");
}

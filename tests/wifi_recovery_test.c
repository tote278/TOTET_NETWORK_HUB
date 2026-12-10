#include <assert.h>
#include <stdio.h>

#include "wifi_recovery.h"

int main(void)
{
    wifi_recovery_t state;
    wifi_recovery_begin(&state, 0, false, false);
    assert(state.phase == WIFI_RECOVERY && wifi_recovery_tick(&state, 1) == WIFI_NONE);

    wifi_recovery_begin(&state, 0, true, true);
    assert(wifi_recovery_tick(&state, 0) == WIFI_CONNECT);
    wifi_recovery_event(&state, WIFI_ASSOCIATED, 1);
    assert(state.phase == WIFI_DHCP && !state.leased);
    wifi_recovery_event(&state, WIFI_GOT_IP, 2);
    assert(state.phase == WIFI_HANDOFF && state.leased);
    assert(wifi_recovery_tick(&state, 5001) == WIFI_NONE);
    assert(wifi_recovery_tick(&state, 5002) == WIFI_PROMOTE);
    wifi_recovery_promoted(&state);
    assert(wifi_recovery_tick(&state, 90001) == WIFI_NONE);
    assert(wifi_recovery_tick(&state, 90002) == WIFI_CLOSE_AP);
    wifi_recovery_event(&state, WIFI_LOST_IP, 91000);
    assert(state.phase == WIFI_DHCP && !state.leased);
    wifi_recovery_event(&state, WIFI_GOT_IP, 92000);
    assert(state.phase == WIFI_HANDOFF && state.leased);

    wifi_recovery_begin(&state, 0, true, true);
    assert(wifi_recovery_tick(&state, 0) == WIFI_CONNECT);
    wifi_recovery_event(&state, WIFI_DISCONNECTED, 7);
    assert(wifi_recovery_tick(&state, 1006) == WIFI_NONE);
    assert(wifi_recovery_tick(&state, 1007) == WIFI_CONNECT);
    wifi_recovery_event(&state, WIFI_DISCONNECTED, 1100);
    assert(wifi_recovery_tick(&state, 3099) == WIFI_NONE);
    assert(wifi_recovery_tick(&state, 3100) == WIFI_CONNECT);
    wifi_recovery_event(&state, WIFI_ASSOCIATED, 3110);
    assert(wifi_recovery_tick(&state, 18109) == WIFI_NONE);
    assert(wifi_recovery_tick(&state, 18110) == WIFI_DISCONNECT);
    wifi_recovery_event(&state, WIFI_DISCONNECTED, 18111);
    wifi_recovery_event(&state, WIFI_GOT_IP, 18112);
    assert(!state.leased && state.phase == WIFI_BACKOFF);
    assert(wifi_recovery_tick(&state, 50000) == WIFI_ROLLBACK);
    assert(state.phase == WIFI_RECOVERY);
    assert(wifi_recovery_tick(&state, 50001) == WIFI_NONE);

    wifi_recovery_begin(&state, 0, true, true);
    assert(wifi_recovery_tick(&state, 0) == WIFI_CONNECT);
    wifi_recovery_event(&state, WIFI_GOT_IP, 1);
    wifi_recovery_event(&state, WIFI_DISCONNECTED, 4999);
    assert(wifi_recovery_tick(&state, 5001) == WIFI_NONE);
    assert(wifi_recovery_tick(&state, 50000) == WIFI_ROLLBACK);
    puts("PASS Wi-Fi recovery deadline, DHCP loss, AP grace, backoff and trial rollback");
}

#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    WIFI_RECOVERY, WIFI_BACKOFF, WIFI_ASSOCIATING, WIFI_DHCP, WIFI_HANDOFF, WIFI_READY
} wifi_phase_t;

typedef enum { WIFI_ASSOCIATED, WIFI_GOT_IP, WIFI_LOST_IP, WIFI_DISCONNECTED } wifi_transition_t;
typedef enum { WIFI_NONE, WIFI_CONNECT, WIFI_DISCONNECT, WIFI_PROMOTE, WIFI_ROLLBACK, WIFI_CLOSE_AP } wifi_action_t;

typedef struct {
    wifi_phase_t phase;
    bool leased, pending;
    unsigned retry_ms;
    uint64_t phase_due, trial_due, promote_due;
} wifi_recovery_t;

void wifi_recovery_begin(wifi_recovery_t *state, uint64_t now, bool configured, bool pending);
void wifi_recovery_event(wifi_recovery_t *state, wifi_transition_t event, uint64_t now);
wifi_action_t wifi_recovery_tick(wifi_recovery_t *state, uint64_t now);
void wifi_recovery_promoted(wifi_recovery_t *state);

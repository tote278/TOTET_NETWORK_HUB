#include "wifi_recovery.h"

void wifi_recovery_begin(wifi_recovery_t *state, uint64_t now, bool configured, bool pending)
{
    *state = (wifi_recovery_t){.phase = configured ? WIFI_BACKOFF : WIFI_RECOVERY,
        .pending = configured && pending, .retry_ms = 1000, .phase_due = now, .trial_due = now + 50000};
}

static void retry(wifi_recovery_t *state, uint64_t now)
{
    state->leased = false;
    state->phase = WIFI_BACKOFF;
    state->phase_due = now + state->retry_ms;
    if (state->retry_ms < 32000) state->retry_ms *= 2;
}

void wifi_recovery_event(wifi_recovery_t *state, wifi_transition_t event, uint64_t now)
{
    switch (event) {
    case WIFI_ASSOCIATED:
        if (state->phase != WIFI_ASSOCIATING) break;
        state->phase = WIFI_DHCP;
        state->phase_due = now + 15000;
        break;
    case WIFI_GOT_IP:
        if (state->phase != WIFI_DHCP && state->phase != WIFI_ASSOCIATING) break;
        state->leased = true;
        state->phase = WIFI_HANDOFF;
        state->phase_due = now + 90000;
        state->promote_due = now + 5000;
        state->retry_ms = 1000;
        break;
    case WIFI_LOST_IP:
        if (!state->leased) break;
        state->leased = false;
        state->phase = WIFI_DHCP;
        state->phase_due = now + 15000;
        break;
    case WIFI_DISCONNECTED:
        if (state->phase != WIFI_BACKOFF && state->phase != WIFI_RECOVERY) retry(state, now);
        break;
    }
}

wifi_action_t wifi_recovery_tick(wifi_recovery_t *state, uint64_t now)
{
    if (state->pending && now >= state->trial_due) {
        state->pending = state->leased = false;
        state->phase = WIFI_RECOVERY;
        return WIFI_ROLLBACK;
    }
    if (state->phase == WIFI_HANDOFF && state->pending && now >= state->promote_due) {
        state->promote_due = now + 1000;
        return WIFI_PROMOTE;
    }
    if (now < state->phase_due) return WIFI_NONE;
    switch (state->phase) {
    case WIFI_BACKOFF:
        state->phase = WIFI_ASSOCIATING;
        state->phase_due = now + 12000;
        return WIFI_CONNECT;
    case WIFI_ASSOCIATING:
    case WIFI_DHCP:
        retry(state, now);
        return WIFI_DISCONNECT;
    case WIFI_HANDOFF:
        state->phase = WIFI_READY;
        return WIFI_CLOSE_AP;
    default:
        return WIFI_NONE;
    }
}

void wifi_recovery_promoted(wifi_recovery_t *state)
{
    state->pending = false;
}

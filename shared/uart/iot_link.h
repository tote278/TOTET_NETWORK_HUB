#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { IOT_CAPABILITY=0x40, IOT_SAMPLE_BYTES=57, IOT_SAMPLE_VERSION=1 };
enum { IOT_JOYSTICK=1, IOT_ENVIRONMENT=2, IOT_COLOR=4, IOT_SWITCH=8 };
enum { IOT_DISABLED, IOT_UNVERIFIED, IOT_READY, IOT_STALE, IOT_ERROR };
enum { IOT_CENTER, IOT_UP, IOT_RIGHT, IOT_DOWN, IOT_LEFT };
enum { IOT_SHORT=1, IOT_LONG=2, IOT_REPEAT=4 };
enum { IOT_GAME_EXIT, IOT_GAME_MENU, IOT_GAME_TRAIL, IOT_GAME_LOOP, IOT_GAME_PAUSE };

typedef struct {
    uint8_t enabled, valid, state[3], errors[3];
    int16_t x, y, temperature_tenths;
    uint16_t raw_x, raw_y, humidity_tenths, environment_age_ms, color_age_ms;
    uint8_t direction, button_sequence, button_event, rgb[3], color_calibrated;
    uint32_t hz[4]; // Red, green, blue, clear.
    uint32_t environment_uptime_ms;
    uint8_t game_state, game_kind, game_score, game_high[2];
} iot_sample_t;

bool iot_sample_encode(const iot_sample_t *sample, uint8_t *bytes);
bool iot_sample_decode(const uint8_t *bytes, size_t size, iot_sample_t *sample);
bool iot_game_command_valid(const uint8_t *bytes, size_t size);

#ifdef __cplusplus
}
#endif

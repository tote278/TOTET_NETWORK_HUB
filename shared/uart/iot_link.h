#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { IOT_CAPABILITY=0x40, IOT_CONTROL_CAPABILITY=0x80, IOT_SAMPLE_BYTES=57, IOT_SAMPLE_VERSION=1, IOT_EXTENDED_VERSION=2 };
enum { IOT_JOYSTICK=1, IOT_ENVIRONMENT=2, IOT_COLOR=4, IOT_SWITCH=8 };
enum { IOT_DISABLED, IOT_UNVERIFIED, IOT_READY, IOT_STALE, IOT_ERROR };
enum { IOT_CENTER, IOT_UP, IOT_RIGHT, IOT_DOWN, IOT_LEFT };
enum { IOT_SHORT=1, IOT_LONG=2, IOT_REPEAT=4 };
enum { IOT_GAME_EXIT, IOT_GAME_MENU, IOT_GAME_TRAIL, IOT_GAME_LOOP, IOT_GAME_PAUSE,
       IOT_GAME_PADDLE, IOT_GAME_BRICKS, IOT_GAME_RUNNER, IOT_GAME_ORBIT, IOT_GAME_ROAD, IOT_GAME_GLIDE, IOT_GAME_STACK };
enum { IOT_CONFIG_ENABLE=1, IOT_CONFIG_AXIS, IOT_CONFIG_COLOR_WHITE, IOT_CONFIG_COLOR_BLACK,
       IOT_CONFIG_JOY_VERIFIED, IOT_CONFIG_VIEW, IOT_CONFIG_VISION };
enum { IOT_VIEW_OFF, IOT_VIEW_TEMP, IOT_VIEW_HUMIDITY, IOT_VIEW_COLOR, IOT_VIEW_CYCLE };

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
bool iot_config_valid(const uint8_t *bytes, size_t size);
const char *iot_color_label(const uint8_t rgb[3]);

#ifdef __cplusplus
}
#endif

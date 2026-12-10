#pragma once
#include "totet_uart.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { DISPLAY_ROLE_MASTER = 1, DISPLAY_ROLE_SLAVE = 2, DISPLAY_TEXT_CAP = 48, DISPLAY_FRAME_CAP = 3 };
enum {
    DISPLAY_CAP_STUDIO = 0x20, DISPLAY_STUDIO_SETTINGS = 5, DISPLAY_STUDIO_DIAGNOSTIC = 6,
    DISPLAY_STUDIO_GLYPH = 7, DISPLAY_STUDIO_TIMELINE = 8, DISPLAY_RENDER_BYTES = 54,
    DISPLAY_MIN_DURATION = 100, DISPLAY_MAX_DURATION = 10000,
};
typedef enum {
    DISPLAY_CLOCK, DISPLAY_DATE, DISPLAY_TEXT, DISPLAY_SINE, DISPLAY_RAIN, DISPLAY_EQ,
    DISPLAY_SNAKE, DISPLAY_STARS, DISPLAY_HEART, DISPLAY_AUTO, DISPLAY_ADDRESS, DISPLAY_STOPWATCH,
    DISPLAY_FIRE, DISPLAY_BOUNCE, DISPLAY_LOADING, DISPLAY_PIXELS, DISPLAY_COUNTDOWN, DISPLAY_PLAYLIST, DISPLAY_MODE_COUNT,
} display_mode_t;

typedef struct {
    uint32_t revision;
    uint8_t mode, brightness, speed, power;
    char text[DISPLAY_TEXT_CAP + 1];
} display_settings_t;

typedef struct {
    uint32_t peer;
    uint16_t sequence;
    bool seen;
} display_replay_t;

typedef enum { DISPLAY_REJECT, DISPLAY_NEW, DISPLAY_DUPLICATE } display_accept_t;

bool display_hello(display_replay_t *link, uint32_t boot, uint8_t role, uint8_t expected);
display_accept_t display_accept(display_replay_t *link, uint32_t boot, uint16_t sequence);
bool display_apply(display_settings_t *settings, uint8_t type, const uint8_t *data, size_t length);
bool display_key(display_settings_t *settings, char key);
bool display_validate_config(const uint8_t *payload, size_t length);
bool display_validate_orientation(const uint8_t *bytes);
uint32_t display_read_u32(const uint8_t *bytes);
void display_write_u32(uint8_t *bytes, uint32_t value);

#ifdef __cplusplus
}
#endif

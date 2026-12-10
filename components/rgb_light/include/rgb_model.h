#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { RGB_OFF, RGB_STATIC, RGB_BLINK, RGB_BREATHE, RGB_RAINBOW, RGB_MIRROR };
typedef struct {
    uint8_t mode, color[3], brightness;
    uint16_t seconds;
} rgb_request_t;

bool rgb_request_valid(const rgb_request_t *request);
bool rgb_render(const rgb_request_t *request, uint64_t elapsed_ms, uint8_t out[3]);

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

enum { LAN_JPEG_LIMIT = 65536, LAN_WIDTH = 352, LAN_HEIGHT = 288 };
typedef struct {
    char ip[16];
    char key[33];
    unsigned fps;
    uint32_t frame_id;
} lan_camera_t;
bool lan_camera_peer(const char *ip);
// NULL on success. A zero size means the bridge has no newer frame.
const char *lan_camera_read(lan_camera_t *camera, uint8_t *jpeg, size_t *size);

#pragma once
#include <stddef.h>
typedef struct {
    const char *path;
    const char *content_type;
    const unsigned char *data;
    size_t length;
} hub_asset_t;
extern const hub_asset_t hub_assets[3];


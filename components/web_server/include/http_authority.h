#pragma once

#include <string.h>

static inline void http_strip_default_port(char *authority)
{
    const size_t length = strlen(authority);
    if (length > 3 && strcmp(authority + length - 3, ":80") == 0) {
        authority[length - 3] = '\0';
    }
}

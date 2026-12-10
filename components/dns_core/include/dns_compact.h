#pragma once
#include "dns_core.h"

#define DNS_COMPACT_HEADER 16
#define DNS_COMPACT_BLOCK 16
#define DNS_COMPACT_MAX_RULES 100000u

typedef struct {
    const uint8_t *data;
    size_t length;
    uint32_t count, blocks;
} dns_compact_t;

// The backing bytes must remain immutable for the lifetime of this index.
bool dns_compact_open(dns_compact_t *index, const uint8_t *raw, size_t length);
bool dns_compact_match(const dns_compact_t *index, const char *domain);
bool dns_compact_at(const dns_compact_t *index, uint32_t ordinal, char domain[DNS_NAME_CAP], bool *suffix);


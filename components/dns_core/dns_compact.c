#include "dns_compact.h"
#include <string.h>

#define EXACT_FLAG 1
#define SUFFIX_FLAG 2

static uint32_t read32(const uint8_t *raw)
{
    return ((uint32_t)raw[0] << 24) | ((uint32_t)raw[1] << 16) |
           ((uint32_t)raw[2] << 8) | raw[3];
}

static uint32_t crc32(const uint8_t *raw, size_t length)
{
    uint32_t checksum = UINT32_MAX;
    for (size_t i = 0; i < length; ++i) {
        checksum ^= raw[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            checksum = (checksum >> 1) ^ ((checksum & 1u) ? UINT32_C(0xedb88320) : 0);
        }
    }
    return ~checksum;
}

static void reverse(const char *input, char *output, size_t length)
{
    for (size_t i = 0; i < length; ++i) output[i] = input[length - i - 1];
    output[length] = 0;
}

static size_t offset(const dns_compact_t *index, uint32_t block)
{
    return read32(index->data + DNS_COMPACT_HEADER + block * 4u);
}

static bool next_record(const dns_compact_t *index, size_t *cursor, char key[DNS_NAME_CAP], uint8_t *flags)
{
    if (*cursor > index->length || index->length - *cursor < 3) return false;
    const uint8_t *item = index->data + *cursor;
    const size_t prefix = item[0], remainder = item[1];
    if (prefix > strlen(key) || !remainder || prefix + remainder >= DNS_NAME_CAP ||
        remainder > index->length - *cursor - 3 || !item[2] || item[2] > 3 ||
        memchr(item + 3, 0, remainder)) return false;
    memcpy(key + prefix, item + 3, remainder);
    key[prefix + remainder] = 0;
    *flags = item[2];
    *cursor += 3 + remainder;
    return true;
}

bool dns_compact_open(dns_compact_t *index, const uint8_t *raw, size_t length)
{
    const unsigned header = DNS_COMPACT_HEADER;
    if (length < header || memcmp(raw, "TCI1", 4) || read32(raw + 12) != length - header) return false;
    uint32_t count = read32(raw + 4);
    if (!count || count > DNS_COMPACT_MAX_RULES) return false;
    const uint32_t blocks = (count + DNS_COMPACT_BLOCK - 1) / DNS_COMPACT_BLOCK;
    if (blocks > (length - header) / 4 || read32(raw + 8) != crc32(raw + header, length - header)) return false;

    dns_compact_t candidate = {.data = raw, .length = length, .count = count, .blocks = blocks};
    size_t cursor = header + blocks * 4u;
    char last[DNS_NAME_CAP] = "", key[DNS_NAME_CAP] = "";
    char domain[DNS_NAME_CAP], canonical[DNS_NAME_CAP];
    uint8_t flags;
    for (uint32_t row = 0; row < count; ++row) {
        if (row % DNS_COMPACT_BLOCK == 0) {
            if (offset(&candidate, row / DNS_COMPACT_BLOCK) != cursor) return false;
            key[0] = 0;
        }
        if (!next_record(&candidate, &cursor, key, &flags) || strcmp(last, key) >= 0) return false;
        reverse(key, domain, strlen(key));
        if (!dns_normalize(domain, canonical) || strcmp(domain, canonical)) return false;
        strcpy(last, key);
    }
    if (cursor != length) return false;
    *index = candidate;
    return true;
}

static uint8_t find_flags(const dns_compact_t *index, const char *key)
{
    uint32_t first = 0, last = index->blocks;
    char decoded[DNS_NAME_CAP];
    uint8_t flags;
    while (first < last) {
        const uint32_t middle = first + (last - first) / 2;
        size_t cursor = offset(index, middle);
        decoded[0] = 0;
        if (!next_record(index, &cursor, decoded, &flags)) return 0;
        if (strcmp(decoded, key) <= 0) first = middle + 1;
        else last = middle;
    }
    if (!first) return 0;
    uint32_t row = (first - 1) * DNS_COMPACT_BLOCK;
    size_t cursor = offset(index, first - 1);
    decoded[0] = 0;
    while (row < first * DNS_COMPACT_BLOCK && row < index->count) {
        if (!next_record(index, &cursor, decoded, &flags)) return 0;
        const int cmp = strcmp(decoded, key);
        if (cmp >= 0) return cmp == 0 ? flags : 0;
        ++row;
    }
    return 0;
}

bool dns_compact_match(const dns_compact_t *index, const char *domain)
{
    size_t length = strlen(domain);
    if (!index->count || !length || length >= DNS_NAME_CAP) return false;
    char key[DNS_NAME_CAP];
    reverse(domain, key, length);
    if (find_flags(index, key)) return true;
    for (size_t i = length; i != 0; --i) {
        if (key[i - 1] == '.') {
            key[i - 1] = 0;
            if (find_flags(index, key) & SUFFIX_FLAG) return true;
        }
    }
    return false;
}

bool dns_compact_at(const dns_compact_t *index, uint32_t ordinal, char domain[DNS_NAME_CAP], bool *suffix)
{
    if (ordinal >= index->count) return false;
    size_t cursor = offset(index, ordinal / DNS_COMPACT_BLOCK);
    char key[DNS_NAME_CAP] = "";
    uint8_t flags = 0;
    for (unsigned i = 0; i <= ordinal % DNS_COMPACT_BLOCK; ++i) {
        if (!next_record(index, &cursor, key, &flags)) return false;
    }
    reverse(key, domain, strlen(key));
    *suffix = (flags & SUFFIX_FLAG) != 0;
    return true;
}


#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dns_compact.h"

int main(int argc, char **argv)
{
    assert(argc == 2);
    FILE *fixture = fopen(argv[1], "rb");
    assert(fixture);
    uint8_t raw[256];
    const size_t size = fread(raw, 1, sizeof(raw), fixture);
    fclose(fixture);
    dns_compact_t index;
    assert(dns_compact_open(&index, raw, size));
    assert(index.count == 4);
    assert(dns_compact_match(&index, "example.test"));
    assert(dns_compact_match(&index, "sub.example.test"));
    assert(!dns_compact_match(&index, "notexample.test"));
    assert(dns_compact_match(&index, "exact.test"));
    assert(!dns_compact_match(&index, "sub.exact.test"));
    assert(dns_compact_match(&index, "long.sub.example.test"));
    char name[DNS_NAME_CAP];
    bool suffix;
    assert(dns_compact_at(&index, 0, name, &suffix));
    assert(!dns_compact_at(&index, 4, name, &suffix));
    for (size_t i = 0; i < size; ++i) {
        assert(!dns_compact_open(&index, raw, i));
        const uint8_t old = raw[i];
        raw[i] ^= 0x80;
        assert(!dns_compact_open(&index, raw, size));
        raw[i] = old;
    }
    puts("PASS compact exact/suffix index, bounds, truncated image and CRC");
}


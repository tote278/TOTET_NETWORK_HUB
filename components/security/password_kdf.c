#include "password_kdf.h"

#include <string.h>

static void wipe(uint8_t *data, size_t bytes)
{
    volatile uint8_t *cursor = data;
    while (bytes--) *cursor++ = 0;
}

bool password_kdf_sha256(const uint8_t salt[16], uint32_t rounds, password_mac_fn mac,
                         void *context, void (*yield_cpu)(void), uint8_t output[32])
{
    uint8_t first[20] = {0};
    uint8_t chain[2][32];
    memcpy(first, salt, 16);
    first[19] = 1;
    bool ok = rounds && mac(context, first, sizeof(first), chain[0]);
    if (ok) memcpy(output, chain[0], sizeof(chain[0]));
    for (uint32_t i = 1; ok && i < rounds; ++i) {
        if (yield_cpu && i % 1024 == 0) yield_cpu();
        uint8_t *next = chain[i & 1];
        ok = mac(context, chain[(i - 1) & 1], sizeof(chain[0]), next);
        if (ok) {
            for (size_t j = 0; j < sizeof(chain[0]); ++j) output[j] ^= next[j];
        }
    }
    if (!ok) wipe(output, sizeof(chain[0]));
    wipe(first, sizeof(first));
    wipe(chain[0], sizeof(chain[0]));
    wipe(chain[1], sizeof(chain[1]));
    return ok;
}

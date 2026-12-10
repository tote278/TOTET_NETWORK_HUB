#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef bool (*password_mac_fn)(void *context, const uint8_t *input, size_t size, uint8_t output[32]);

/* PBKDF2's first SHA-256 block, used for the 32-byte administrator digest. */
bool password_kdf_sha256(const uint8_t salt[16], uint32_t rounds, password_mac_fn mac,
                         void *context, void (*yield_cpu)(void), uint8_t output[32]);

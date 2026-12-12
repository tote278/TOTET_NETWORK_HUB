#include "hub_security.h"
#include "password_kdf.h"
#include <string.h>
#include "esp_random.h"
#include "esp_timer.h"
#include "mbedtls/constant_time.h"
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PBKDF_ROUNDS 120000
static char session[HUB_TOKEN_LEN + 1], csrf[HUB_CSRF_LEN + 1];
static int64_t expires_at, retry_at, bridge_expires_at;
static char bridge_token[HUB_TOKEN_LEN + 1];
static unsigned failures;
static uint32_t last_hash_us;

static bool hmac_sha256(void *context, const uint8_t *input, size_t size, uint8_t output[32])
{
    mbedtls_md_context_t *md = context;
    return mbedtls_md_hmac_reset(md) == 0 && mbedtls_md_hmac_update(md, input, size) == 0 &&
           mbedtls_md_hmac_finish(md, output) == 0;
}

static void yield_hash_cpu(void)
{
    vTaskDelay(1);
}

static bool derive(const char *password, const uint8_t *salt, uint8_t out[32])
{
    const int64_t started = esp_timer_get_time();
    mbedtls_md_context_t md;
    mbedtls_md_init(&md);
    const mbedtls_md_info_t *algorithm = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    const bool success = algorithm && mbedtls_md_setup(&md, algorithm, 1) == 0 &&
        mbedtls_md_hmac_starts(&md, (const unsigned char *)password, strlen(password)) == 0 &&
        password_kdf_sha256(salt, PBKDF_ROUNDS, hmac_sha256, &md, yield_hash_cpu, out);
    mbedtls_md_free(&md);
    last_hash_us = (uint32_t)(esp_timer_get_time() - started);
    return success;
}

uint32_t security_hash_measurement_us(void) { return last_hash_us; }

bool security_valid_password(const char *password)
{
    const size_t length = password ? strlen(password) : 0;
    return length >= 12 && length <= 64;
}

bool security_set_password(hub_config_t *candidate, const char *password)
{
    esp_fill_random(candidate->salt, sizeof(candidate->salt));
    candidate->admin_set = derive(password, candidate->salt, candidate->digest);
    return candidate->admin_set;
}

bool security_check_password(const hub_config_t *config, const char *password)
{
    uint8_t digest[32];
    const bool valid = security_valid_password(password) && derive(password, config->salt, digest)
        && mbedtls_ct_memcmp(digest, config->digest, sizeof(digest)) == 0;
    mbedtls_platform_zeroize(digest, sizeof(digest));
    return valid;
}

bool security_login_allowed(void)
{
    if (retry_at && esp_timer_get_time() >= retry_at) {
        retry_at = failures = 0;
    }
    return !retry_at;
}

void security_login_failed(void)
{
    if (++failures == 5) {
        retry_at = esp_timer_get_time() + 60000000;
    }
}

static void hex_token(char *token, size_t size)
{
    static const char hex[] = "0123456789abcdef";
    uint8_t bytes[HUB_TOKEN_LEN / 2];
    esp_fill_random(bytes, size / 2);
    for (size_t i = 0; i < size / 2; ++i) {
        token[i * 2] = hex[bytes[i] >> 4];
        token[i * 2 + 1] = hex[bytes[i] & 15];
    }
    token[size] = 0;
    mbedtls_platform_zeroize(bytes, sizeof(bytes));
}

void security_bridge_open(void)
{
    hex_token(bridge_token, HUB_TOKEN_LEN);
    bridge_expires_at = esp_timer_get_time() + HUB_SESSION_SECONDS * INT64_C(1000000);
    retry_at = failures = 0;
}

void security_bridge_close(void)
{
    bridge_expires_at = 0;
    mbedtls_platform_zeroize(bridge_token, sizeof(bridge_token));
}

bool security_bridge_matches(const char *token)
{
    return bridge_expires_at > esp_timer_get_time() && strlen(token) == HUB_TOKEN_LEN &&
           mbedtls_ct_memcmp(bridge_token, token, HUB_TOKEN_LEN) == 0;
}

const char *security_bridge_token(void) { return bridge_token; }

void security_open(void)
{
    hex_token(session, HUB_TOKEN_LEN);
    hex_token(csrf, HUB_CSRF_LEN);
    expires_at = esp_timer_get_time() + HUB_SESSION_SECONDS * INT64_C(1000000);
    retry_at = failures = 0;
}

void security_close(void)
{
    expires_at = 0;
    mbedtls_platform_zeroize(session, sizeof(session));
    mbedtls_platform_zeroize(csrf, sizeof(csrf));
}

bool security_session_matches(const char *token)
{
    return expires_at > esp_timer_get_time() && strlen(token) == HUB_TOKEN_LEN
        && mbedtls_ct_memcmp(session, token, HUB_TOKEN_LEN) == 0;
}

bool security_csrf_matches(const char *token)
{
    return strlen(token) == HUB_CSRF_LEN && mbedtls_ct_memcmp(csrf, token, HUB_CSRF_LEN) == 0;
}

const char *security_csrf(void) { return csrf; }
const char *security_session(void) { return session; }


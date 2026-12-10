#include "config_manager.h"
#include <string.h>
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define CONFIG_SCHEMA 1
#define KEY "settings"
#define PENDING_KEY "wifi_trial"
#define ROLLBACK_KEY "wifi_reverted"
#define RECOVERY_KEY "setup_key"
static nvs_handle_t storage;
static SemaphoreHandle_t config_lock;
static hub_config_t current, pending;
static bool trial, reverted;

static const hub_config_t defaults = {
    .schema = CONFIG_SCHEMA, .hostname = "totet-hub", .dns_enabled = 1, .dns_logging = 1,
};

bool config_valid_hostname(const char *value)
{
    const size_t len = strlen(value);
    if (len == 0 || len > 32 || value[0] == '-' || value[len - 1] == '-') {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        const char c = value[i];
        if (!(c == '-' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) {
            return false;
        }
    }
    return true;
}

static bool valid_config(const hub_config_t *config, size_t length)
{
    return length == sizeof(*config) && config->schema == CONFIG_SCHEMA &&
           memchr(config->hostname, 0, sizeof(config->hostname)) &&
           memchr(config->wifi_ssid, 0, sizeof(config->wifi_ssid)) &&
           memchr(config->wifi_password, 0, sizeof(config->wifi_password)) &&
           config_valid_hostname(config->hostname);
}

static esp_err_t erase_key(const char *key)
{
    const esp_err_t error = nvs_erase_key(storage, key);
    return error == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : error;
}

static esp_err_t write_settings(const char *key, const hub_config_t *candidate)
{
    const esp_err_t error = nvs_set_blob(storage, key, candidate, sizeof(*candidate));
    return error == ESP_OK ? nvs_commit(storage) : error;
}

esp_err_t config_init(void)
{
    esp_err_t error = nvs_flash_init();
    if (error != ESP_OK) return error;
    error = nvs_open("totet", NVS_READWRITE, &storage);
    if (error != ESP_OK) return error;
    config_lock = xSemaphoreCreateMutex();
    if (!config_lock) return ESP_ERR_NO_MEM;
    size_t length = sizeof(current);
    error = nvs_get_blob(storage, KEY, &current, &length);
    if (error == ESP_ERR_NVS_NOT_FOUND) current = defaults;
    else if (error != ESP_OK || !valid_config(&current, length)) return ESP_ERR_INVALID_STATE;

    uint8_t rollback = 0;
    reverted = nvs_get_u8(storage, ROLLBACK_KEY, &rollback) == ESP_OK && rollback == 1;
    length = sizeof(pending);
    error = nvs_get_blob(storage, PENDING_KEY, &pending, &length);
    if (error == ESP_OK && valid_config(&pending, length) && pending.wifi_ssid[0] &&
        memcmp(&pending, &current, sizeof(current)) != 0) {
        trial = true;
        reverted = false;
    } else if (error != ESP_ERR_NVS_NOT_FOUND) {
        // A torn cleanup after successful promotion may leave a duplicate trial.
        if (erase_key(PENDING_KEY) == ESP_OK) (void)nvs_commit(storage);
        explicit_bzero(&pending, sizeof(pending));
    }
    return ESP_OK;
}

void config_read(hub_config_t *out)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    *out = current;
    xSemaphoreGive(config_lock);
}

esp_err_t config_save(const hub_config_t *candidate)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    const esp_err_t error = trial ? ESP_ERR_INVALID_STATE : write_settings(KEY, candidate);
    if (error == ESP_OK) current = *candidate;
    xSemaphoreGive(config_lock);
    return error;
}

bool config_read_wifi_trial(hub_config_t *out)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    const bool active = trial;
    if (active && out) *out = pending;
    xSemaphoreGive(config_lock);
    return active;
}

esp_err_t config_stage_wifi(const hub_config_t *candidate)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    const esp_err_t error = trial ? ESP_ERR_INVALID_STATE : write_settings(PENDING_KEY, candidate);
    if (error == ESP_OK) {
        pending = *candidate;
        trial = true;
        reverted = false;
    }
    xSemaphoreGive(config_lock);
    return error;
}

esp_err_t config_finish_wifi(bool promote, hub_config_t *applied)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    esp_err_t error = !trial ? ESP_ERR_INVALID_STATE : ESP_OK;
    if (error == ESP_OK && promote) error = write_settings(KEY, &pending);
    if (error == ESP_OK && !promote) {
        error = nvs_set_u8(storage, ROLLBACK_KEY, 1);
        if (error == ESP_OK) error = erase_key(PENDING_KEY);
        if (error == ESP_OK) error = nvs_commit(storage);
    }
    if (error == ESP_OK) {
        if (promote) {
            current = pending;
            if (erase_key(PENDING_KEY) == ESP_OK && erase_key(ROLLBACK_KEY) == ESP_OK) (void)nvs_commit(storage);
        }
        reverted = !promote;
        trial = false;
        if (applied) *applied = current;
        explicit_bzero(&pending, sizeof(pending));
    }
    xSemaphoreGive(config_lock);
    return error;
}

bool config_wifi_rolled_back(void)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    const bool value = reverted;
    xSemaphoreGive(config_lock);
    return value;
}

esp_err_t config_recovery_key(uint8_t key[10])
{
    uint8_t stored[10];
    size_t length = sizeof(stored);
    esp_err_t error = nvs_get_blob(storage, RECOVERY_KEY, stored, &length);
    if (error == ESP_OK && length == sizeof(stored)) {
        memcpy(key, stored, sizeof(stored));
    } else if (error == ESP_OK || error == ESP_ERR_NVS_NOT_FOUND || error == ESP_ERR_NVS_INVALID_LENGTH) {
        error = nvs_set_blob(storage, RECOVERY_KEY, key, sizeof(stored));
        if (error == ESP_OK) error = nvs_commit(storage);
    }
    explicit_bzero(stored, sizeof(stored));
    return error;
}

esp_err_t config_reset(void)
{
    xSemaphoreTake(config_lock, portMAX_DELAY);
    esp_err_t error = erase_key(PENDING_KEY);
    if (error == ESP_OK) error = erase_key(ROLLBACK_KEY);
    if (error == ESP_OK) error = erase_key(RECOVERY_KEY);
    if (error == ESP_OK) error = erase_key(KEY);
    if (error == ESP_OK) error = nvs_commit(storage);
    if (error == ESP_OK) {
        explicit_bzero(&pending, sizeof(pending));
        trial = reverted = false;
        current = defaults;
    }
    xSemaphoreGive(config_lock);
    return error;
}


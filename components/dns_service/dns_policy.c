#include "dns_policy.h"
#include "dns_compact.h"
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

enum { IMPORTED, ALLOW, DENY, LISTS };
#define CUSTOM_CAPACITY 48
#define PREVIEW_CAPACITY 32
#define PARTITION "dns_rules"
#define COMPACT_KEY "compact_v1"
#define COMPACT_BASE_LIMIT (32u * 1024u)
#define COMPACT_PSRAM_LIMIT (64u * 1024u)
#define INTERNAL_RESERVE (64u * 1024u)

static const char *const keys[LISTS] = {"imported", "allow", "deny"};
static const char *const fields[LISTS] = {"built_in", "allow", "deny"};
static dns_rules_t active[LISTS];
static dns_compact_t compact;
static size_t imported_capacity = 256, imported_bytes = 8192;
static bool in_psram;
static bool storage_ready;
static nvs_handle_t handle;
static SemaphoreHandle_t policy_lock;

static void release(dns_rules_t *rules)
{
    free(rules->items);
    free(rules->text);
    *rules = (dns_rules_t){0};
}

static void *allocation(size_t count, bool external)
{
    uint32_t caps = MALLOC_CAP_8BIT | (external ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL);
    return heap_caps_malloc(count, caps);
}

static hub_rule_result_t candidate(unsigned bucket, const char *raw, size_t length, dns_rules_t *rules)
{
    size_t limit = bucket == IMPORTED ? imported_bytes : CUSTOM_CAPACITY * (DNS_NAME_CAP + 3);
    size_t capacity = bucket == IMPORTED ? imported_capacity : CUSTOM_CAPACITY;
    if (length > limit) return HUB_RULES_LIMIT;
    if (!length) return HUB_RULES_OK;
    // Allocate an upper bound on the count from the body, capped per profile.
    size_t lines = 1;
    for (size_t i = 0; i < length; ++i) lines += raw[i] == '\n';
    if (lines < capacity) capacity = lines;
    rules->capacity = capacity;
    rules->bytes_capacity = length + 1;
    const bool external = in_psram && bucket == IMPORTED;
    rules->items = allocation(capacity * sizeof(dns_rule_t), external);
    rules->text = allocation(rules->bytes_capacity, external);
    if (!rules->items || !rules->text) {
        release(rules);
        return HUB_RULES_STORAGE;
    }
    const dns_rule_result_t outcome = dns_rules_load(rules, raw, length);
    if (outcome == DNS_RULE_OK) return HUB_RULES_OK;
    release(rules);
    return outcome == DNS_RULE_LIMIT ? HUB_RULES_LIMIT : HUB_RULES_INVALID;
}

size_t dns_service_compact_limit(void)
{
    return in_psram ? COMPACT_PSRAM_LIMIT : COMPACT_BASE_LIMIT;
}

uint8_t *dns_service_compact_buffer(size_t length)
{
    if (length < DNS_COMPACT_HEADER || length > dns_service_compact_limit()) return NULL;
    const uint32_t caps = MALLOC_CAP_8BIT | (in_psram ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL);
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) <
        INTERNAL_RESERVE + (in_psram ? 0 : length)) return NULL;
    if (heap_caps_get_largest_free_block(caps) < length) return NULL;
    return heap_caps_malloc(length, caps);
}

static hub_rule_result_t load_text(unsigned bucket, dns_rules_t *rules)
{
    size_t length = 0;
    esp_err_t err = nvs_get_blob(handle, keys[bucket], NULL, &length);
    if (err == ESP_ERR_NVS_NOT_FOUND) return HUB_RULES_OK;
    if (err != ESP_OK) return HUB_RULES_STORAGE;
    size_t limit = bucket == IMPORTED ? imported_bytes : CUSTOM_CAPACITY * (DNS_NAME_CAP + 3);
    if (length > limit) return HUB_RULES_LIMIT;
    if (!length) return HUB_RULES_OK;
    char *raw = allocation(length, in_psram && bucket == IMPORTED);
    if (!raw) return HUB_RULES_STORAGE;
    hub_rule_result_t result = nvs_get_blob(handle, keys[bucket], raw, &length) == ESP_OK ?
        candidate(bucket, raw, length, rules) : HUB_RULES_STORAGE;
    free(raw);
    return result;
}

bool dns_policy_init(bool use_psram)
{
    policy_lock = xSemaphoreCreateMutex();
    if (!policy_lock) return false;
    in_psram = use_psram;
    if (in_psram) {
        imported_capacity = 2048;
        imported_bytes = 65536;
    }
    storage_ready = nvs_flash_init_partition(PARTITION) == ESP_OK &&
        nvs_open_from_partition(PARTITION, "settings", NVS_READWRITE, &handle) == ESP_OK;
    if (!storage_ready) return true;
    size_t length = 0;
    if (nvs_get_blob(handle, COMPACT_KEY, NULL, &length) == ESP_OK) {
        uint8_t *buffer = dns_service_compact_buffer(length);
        if (buffer && (nvs_get_blob(handle, COMPACT_KEY, buffer, &length) != ESP_OK ||
                       !dns_compact_open(&compact, buffer, length))) {
            free(buffer);
        }
    }
    for (unsigned bucket = compact.count ? ALLOW : IMPORTED; bucket < LISTS; ++bucket) {
        (void)load_text(bucket, &active[bucket]);
    }
    return true;
}

size_t dns_service_import_limit(void) { return imported_bytes; }

static bool erase_compact(void)
{
    const esp_err_t error = nvs_erase_key(handle, COMPACT_KEY);
    return error == ESP_ERR_NVS_NOT_FOUND || (error == ESP_OK && nvs_commit(handle) == ESP_OK);
}

hub_rule_result_t dns_service_replace_compact(uint8_t *body, size_t length)
{
    if (length > dns_service_compact_limit()) return HUB_RULES_LIMIT;
    dns_compact_t next = {0};
    if (!dns_compact_open(&next, body, length)) return HUB_RULES_INVALID;
    if (!storage_ready || nvs_set_blob(handle, COMPACT_KEY, body, length) != ESP_OK ||
        nvs_commit(handle) != ESP_OK) return HUB_RULES_STORAGE;

    xSemaphoreTake(policy_lock, portMAX_DELAY);
    const uint8_t *old_body = compact.data;
    dns_rules_t old_rules = active[IMPORTED];
    active[IMPORTED] = (dns_rules_t){0};
    compact = next;
    xSemaphoreGive(policy_lock);
    free((void *)old_body);
    release(&old_rules);
    return HUB_RULES_OK;
}

hub_rule_result_t dns_service_rollback_compact(void)
{
    if (!compact.count) return HUB_RULES_NOT_ACTIVE;
    if (!storage_ready) return HUB_RULES_STORAGE;
    dns_rules_t previous = {0};
    hub_rule_result_t result = load_text(IMPORTED, &previous);
    if (result != HUB_RULES_OK) return result;
    if (!erase_compact()) {
        release(&previous);
        return HUB_RULES_STORAGE;
    }
    xSemaphoreTake(policy_lock, portMAX_DELAY);
    const uint8_t *old = compact.data;
    compact = (dns_compact_t){0};
    active[IMPORTED] = previous;
    xSemaphoreGive(policy_lock);
    free((void *)old);
    return HUB_RULES_OK;
}

static hub_rule_result_t replace(unsigned bucket, const char *raw, size_t length)
{
    dns_rules_t next = {0};
    hub_rule_result_t result = candidate(bucket, raw, length, &next);
    if (result != HUB_RULES_OK) return result;
    if (!storage_ready) {
        release(&next);
        return HUB_RULES_STORAGE;
    }
    // One NVS value per list. Validate and build the whole index before committing it.
    esp_err_t err = length ? nvs_set_blob(handle, keys[bucket], raw, length)
                           : nvs_erase_key(handle, keys[bucket]);
    if (!length && err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err != ESP_OK || nvs_commit(handle) != ESP_OK || (bucket == IMPORTED && !erase_compact())) {
        release(&next);
        return HUB_RULES_STORAGE;
    }
    xSemaphoreTake(policy_lock, portMAX_DELAY);
    dns_rules_t old = active[bucket];
    const uint8_t *old_compact = NULL;
    if (bucket == IMPORTED) {
        old_compact = compact.data;
        compact = (dns_compact_t){0};
    }
    active[bucket] = next;
    xSemaphoreGive(policy_lock);
    free((void *)old_compact);
    release(&old);
    return HUB_RULES_OK;
}

hub_rule_result_t dns_service_replace_rules(const char *body, size_t length)
{
    return replace(IMPORTED, body, length);
}

hub_rule_result_t dns_service_edit_rule(bool allow, const char *domain, bool suffix, bool remove)
{
    char name[DNS_NAME_CAP];
    if (!domain || !dns_normalize(domain, name)) return HUB_RULES_INVALID;
    unsigned bucket = allow ? ALLOW : DENY;
    const size_t limit = CUSTOM_CAPACITY * (DNS_NAME_CAP + 3);
    char *raw = malloc(limit);
    if (!raw) return HUB_RULES_STORAGE;
    size_t offset = 0, count = 0;
    xSemaphoreTake(policy_lock, portMAX_DELAY);
    const dns_rules_t *rules = &active[bucket];
    for (size_t i = 0; i < rules->count; ++i) {
        const dns_rule_t *item = &rules->items[i];
        if (item->suffix == suffix && strcmp(item->domain, name) == 0) continue;
        if (item->suffix) {
            memcpy(raw + offset, "*.", 2);
            offset += 2;
        }
        const size_t len = strlen(item->domain);
        memcpy(raw + offset, item->domain, len);
        offset += len;
        raw[offset++] = '\n';
        ++count;
    }
    xSemaphoreGive(policy_lock);
    if (!remove && count == CUSTOM_CAPACITY) {
        free(raw);
        return HUB_RULES_LIMIT;
    }
    if (!remove) {
        if (suffix) {
            memcpy(raw + offset, "*.", 2);
            offset += 2;
        }
        const size_t len = strlen(name);
        memcpy(raw + offset, name, len);
        offset += len;
        raw[offset++] = '\n';
    }
    hub_rule_result_t result = replace(bucket, raw, offset);
    free(raw);
    return result;
}

bool dns_policy_blocks(const char *name)
{
    xSemaphoreTake(policy_lock, portMAX_DELAY);
    const bool blocked = !dns_rules_match(&active[ALLOW], name) &&
        (dns_rules_match(&active[DENY], name) || (compact.count ? dns_compact_match(&compact, name) :
                                                dns_rules_match(&active[IMPORTED], name)));
    xSemaphoreGive(policy_lock);
    return blocked;
}

cJSON *dns_service_rules(void)
{
    cJSON *root = cJSON_CreateObject();
    xSemaphoreTake(policy_lock, portMAX_DELAY);
    size_t indexed = 0;
    for (unsigned bucket = 0; bucket < LISTS; ++bucket) {
        const dns_rules_t *rules = &active[bucket];
        cJSON *array = cJSON_AddArrayToObject(root, fields[bucket]);
        const bool is_compact = bucket == IMPORTED && compact.count;
        size_t count = is_compact ? compact.count : rules->count;
        size_t limit = bucket == IMPORTED && count > PREVIEW_CAPACITY ? PREVIEW_CAPACITY : count;
        for (size_t i = 0; i < limit; ++i) {
            char decoded[DNS_NAME_CAP];
            bool suffix;
            const char *domain;
            if (is_compact) {
                if (!dns_compact_at(&compact, i, decoded, &suffix)) break;
                domain = decoded;
            } else {
                domain = rules->items[i].domain;
                suffix = rules->items[i].suffix;
            }
            cJSON *item = cJSON_CreateObject();
            if (!cJSON_AddItemToArray(array, item)) {
                cJSON_Delete(item);
                break;
            }
            cJSON_AddStringToObject(item, "domain", domain);
            cJSON_AddStringToObject(item, "mode", suffix ? "suffix" : "exact");
        }
        indexed += rules->bytes_capacity + rules->capacity * sizeof(dns_rule_t);
    }
    cJSON_AddNumberToObject(root, "imported_count", compact.count ? compact.count : active[IMPORTED].count);
    cJSON_AddBoolToObject(root, "compact_active", compact.count != 0);
    cJSON_AddNumberToObject(root, "compact_bytes_limit", dns_service_compact_limit());
    cJSON_AddNumberToObject(root, "import_limit", imported_capacity);
    cJSON_AddNumberToObject(root, "import_bytes_limit", imported_bytes);
    cJSON_AddNumberToObject(root, "indexed_bytes", indexed + compact.length);
    cJSON_AddBoolToObject(root, "persistent", storage_ready);
    xSemaphoreGive(policy_lock);
    return root;
}

void dns_policy_load_upstreams(uint32_t addresses[2])
{
    size_t length = sizeof(uint32_t) * 2;
    if (!storage_ready || nvs_get_blob(handle, "upstreams", addresses, &length) != ESP_OK ||
        length != sizeof(uint32_t) * 2) memset(addresses, 0, sizeof(uint32_t) * 2);
}

esp_err_t dns_policy_save_upstreams(const uint32_t addresses[2])
{
    if (!storage_ready) return ESP_ERR_INVALID_STATE;
    esp_err_t error = nvs_set_blob(handle, "upstreams", addresses, 2 * sizeof(uint32_t));
    return error == ESP_OK ? nvs_commit(handle) : error;
}

esp_err_t dns_service_reset_rules(void)
{
    if (!storage_ready) return ESP_ERR_INVALID_STATE;
    esp_err_t err = nvs_erase_all(handle);
    if (err == ESP_OK) err = nvs_commit(handle);
    if (err != ESP_OK) return err;
    xSemaphoreTake(policy_lock, portMAX_DELAY);
    for (unsigned i = 0; i < LISTS; ++i) release(&active[i]);
    const uint8_t *old = compact.data;
    compact = (dns_compact_t){0};
    xSemaphoreGive(policy_lock);
    free((void *)old);
    return ESP_OK;
}


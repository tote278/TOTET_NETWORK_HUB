#include "system_manager.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

#define LOG_CAPACITY 32
typedef struct {
    const char *event;
    uint32_t uptime_s;
} log_entry_t;
static log_entry_t entries[LOG_CAPACITY];
static uint16_t next, count;
static portMUX_TYPE log_lock = portMUX_INITIALIZER_UNLOCKED;
static uint32_t flash_size, image_size, psram_size;
static esp_timer_handle_t restart_timer;

static void restart_callback(void *arg)
{
    esp_restart();
}

uint32_t system_uptime(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000000);
}

static const char *reset_name(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power_on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_TASK_WDT: return "task_watchdog";
    case ESP_RST_INT_WDT: return "interrupt_watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep_sleep";
    case ESP_RST_EXT: return "external";
    default: return "unknown";
    }
}

void system_start(void)
{
    const esp_timer_create_args_t timer = {.callback = restart_callback, .name = "hub_restart"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &restart_timer));
    if (esp_flash_get_physical_size(NULL, &flash_size) != ESP_OK) {
        flash_size = 0;
    }
    psram_size = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running != NULL) {
        const esp_partition_pos_t position = {.offset = running->address, .size = running->size};
        esp_image_metadata_t metadata = {0};
        if (esp_image_get_metadata(&position, &metadata) == ESP_OK) {
            image_size = metadata.image_len;
        }
    }
    ESP_LOGW("totet", "Flash: %lu; PSRAM heap: %lu; reset: %s",
             (unsigned long)flash_size, (unsigned long)psram_size, reset_name());
    system_record("hub_started");
}

void system_schedule_restart(void)
{
    if (!esp_timer_is_active(restart_timer)) {
        ESP_ERROR_CHECK(esp_timer_start_once(restart_timer, 1500000));
    }
}

void system_record(const char *event)
{
    portENTER_CRITICAL(&log_lock);
    entries[next] = (log_entry_t){.event = event, .uptime_s = system_uptime()};
    next = (next + 1) % LOG_CAPACITY;
    if (count < LOG_CAPACITY) {
        count++;
    }
    portEXIT_CRITICAL(&log_lock);
}

cJSON *system_logs(void)
{
    log_entry_t snapshot[LOG_CAPACITY];
    portENTER_CRITICAL(&log_lock);
    uint16_t length = count;
    for (uint16_t i = 0; i < length; ++i) {
        snapshot[i] = entries[(next + LOG_CAPACITY - 1 - i) % LOG_CAPACITY];
    }
    portEXIT_CRITICAL(&log_lock);
    cJSON *root = cJSON_CreateObject();
    cJSON *items = cJSON_AddArrayToObject(root, "items");
    for (uint16_t i = 0; i < length; ++i) {
        cJSON *item = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(items, item)) {
            cJSON_Delete(item);
            break;
        }
        cJSON_AddStringToObject(item, "event", snapshot[i].event);
        cJSON_AddNumberToObject(item, "uptime_s", snapshot[i].uptime_s);
    }
    return root;
}

static void nullable(cJSON *root, const char *key, uint32_t value)
{
    if (value) {
        cJSON_AddNumberToObject(root, key, value);
    } else {
        cJSON_AddNullToObject(root, key);
    }
}

void system_add_metrics(cJSON *root)
{
    cJSON_AddStringToObject(root, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(root, "reset_reason", reset_name());
    cJSON_AddNumberToObject(root, "uptime_s", system_uptime());
    cJSON_AddNumberToObject(root, "heap_free_bytes", heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    cJSON_AddNumberToObject(root, "heap_min_bytes", heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    cJSON_AddNumberToObject(root, "psram_total_bytes", psram_size);
    cJSON_AddNumberToObject(root, "psram_free_bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    nullable(root, "flash_total_bytes", flash_size);
    nullable(root, "flash_app_bytes", image_size);
}


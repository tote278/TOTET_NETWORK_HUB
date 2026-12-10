#pragma once
#include "cJSON.h"
#include "dns_engine.h"
#include "esp_err.h"

typedef enum { HUB_RULES_OK, HUB_RULES_INVALID, HUB_RULES_LIMIT, HUB_RULES_STORAGE, HUB_RULES_NOT_ACTIVE } hub_rule_result_t;

esp_err_t dns_service_start(bool enabled, bool logging);
bool dns_service_available(void);
bool dns_service_totals(uint32_t *total, uint32_t *blocked);
size_t dns_service_stack_min_bytes(void);
void dns_service_configure(bool enabled, bool logging);
void dns_service_pause(uint32_t seconds);
void dns_service_clear_cache(void);
cJSON *dns_service_stats(void);
cJSON *dns_service_performance(void);
cJSON *dns_service_upstreams(void);
bool dns_service_upstream_is_local(uint32_t address);
esp_err_t dns_service_set_upstreams(const uint32_t addresses[2]);
cJSON *dns_service_queries(void);
cJSON *dns_service_rules(void);
size_t dns_service_import_limit(void);
size_t dns_service_compact_limit(void);
uint8_t *dns_service_compact_buffer(size_t length);
// Takes ownership of the buffer only on success.
hub_rule_result_t dns_service_replace_compact(uint8_t *body, size_t length);
hub_rule_result_t dns_service_rollback_compact(void);
hub_rule_result_t dns_service_replace_rules(const char *body, size_t length);
hub_rule_result_t dns_service_edit_rule(bool allow, const char *domain, bool suffix, bool remove);
esp_err_t dns_service_reset_rules(void);


#pragma once
#include "dns_core.h"

#define DNS_QUERY_CAP 1232
#define DNS_RESPONSE_CAP 4096
#define DNS_CACHE_PACKET_CAP 1232

typedef struct {
    dns_question_t question;
    uint16_t udp_limit;
    bool cacheable;
    bool edns;
} dns_request_t;

typedef enum { DNS_REPLY_REJECT, DNS_REPLY_COMPLETE, DNS_REPLY_TRUNCATED } dns_reply_t;

bool dns_request_parse(const uint8_t *packet, size_t length, dns_request_t *req);
dns_reply_t dns_response_check(const uint8_t *packet, size_t length, const dns_request_t *req, uint16_t id);
size_t dns_build_reply(const uint8_t *query, const dns_request_t *req, uint8_t *response, uint8_t code, bool truncated);
void dns_echo_request(uint8_t *response, const uint8_t *query, const dns_request_t *req);
uint32_t dns_response_cache_ttl(const uint8_t *packet, size_t length);
bool dns_response_age(uint8_t *packet, size_t length, uint32_t seconds);

typedef struct {
    char name[DNS_NAME_CAP];
    uint64_t inserted_ms, used_ms, expires_ms;
    uint16_t size, type, class_code;
    bool edns;
    uint8_t packet[DNS_CACHE_PACKET_CAP];
} dns_cache_entry_t;

typedef struct {
    dns_cache_entry_t *entries;
    size_t capacity;
} dns_cache_t;

void dns_cache_clear(dns_cache_t *cache);
size_t dns_cache_count(dns_cache_t *cache, uint64_t now_ms);
void dns_cache_put(dns_cache_t *cache, const dns_request_t *req, const uint8_t *ans, size_t size, uint64_t now_ms);
size_t dns_cache_get(dns_cache_t *cache, const dns_request_t *req, const uint8_t *query, uint8_t *ans, uint64_t now_ms);

typedef struct {
    unsigned revision;
    bool filtering;
} dns_filter_epoch_t;

void dns_cache_invalidate(dns_cache_t *cache, dns_filter_epoch_t *epoch);
bool dns_cache_sync_filter(dns_cache_t *cache, dns_filter_epoch_t *epoch, bool enabled,
                           uint64_t pause_until, uint64_t now_ms);

typedef enum { DNS_FILTER_KEEP, DNS_FILTER_BLOCK, DNS_FILTER_RETRY } dns_filter_reply_t;
dns_filter_reply_t dns_filter_reply(bool prepared_blocked, bool currently_blocked);

typedef struct {
    const char *domain;
    bool suffix;
} dns_rule_t;

typedef struct {
    char *text;
    size_t bytes_capacity;
    dns_rule_t *items;
    size_t capacity, count, bytes;
} dns_rules_t;

typedef enum { DNS_RULE_OK, DNS_RULE_INVALID, DNS_RULE_LIMIT } dns_rule_result_t;

dns_rule_result_t dns_rules_load(dns_rules_t *rules, const char *text, size_t len);
bool dns_rules_match(const dns_rules_t *rules, const char *name);


#include "dns_engine.h"
#include <stdlib.h>
#include <string.h>

void dns_cache_invalidate(dns_cache_t *cache, dns_filter_epoch_t *epoch)
{
    dns_cache_clear(cache);
    ++epoch->revision;
}

bool dns_cache_sync_filter(dns_cache_t *cache, dns_filter_epoch_t *epoch, bool enabled,
                           uint64_t pause_until, uint64_t now_ms)
{
    const bool filtering = enabled && now_ms >= pause_until;
    if (filtering != epoch->filtering) {
        epoch->filtering = filtering;
        dns_cache_invalidate(cache, epoch);
    }
    return filtering;
}

dns_filter_reply_t dns_filter_reply(bool prepared_blocked, bool currently_blocked)
{
    if (prepared_blocked == currently_blocked) return DNS_FILTER_KEEP;
    return currently_blocked ? DNS_FILTER_BLOCK : DNS_FILTER_RETRY;
}
static uint16_t read16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

static uint32_t read32(const uint8_t *p)
{
    return ((uint32_t)read16(p) << 16) | read16(p + 2);
}

static void write32(uint8_t *p, uint32_t value)
{
    p[0] = value >> 24;
    p[1] = value >> 16;
    p[2] = value >> 8;
    p[3] = value;
}

static bool read_question(const uint8_t *packet, size_t length, dns_question_t *question)
{
    const size_t header = 12;
    if (length < header || read16(packet + 4) != 1) {
        return false;
    }
    size_t name_len;
    if (!dns_decode_name(packet + header, length - header, 0, question->name, &name_len) ||
        length - header - name_len < 4) {
        return false;
    }
    const uint8_t *tail = packet + header + name_len;
    question->id = read16(packet);
    question->type = read16(tail);
    question->class_code = read16(tail + 2);
    question->end = header + name_len + 4;
    return true;
}

bool dns_request_parse(const uint8_t *packet, size_t length, dns_request_t *req)
{
    if (length > DNS_QUERY_CAP || !dns_parse_question(packet, length, &req->question)) {
        return false;
    }
    const uint16_t additional = read16(packet + 10);
    req->udp_limit = 512;
    req->edns = additional != 0;
    req->cacheable = (packet[2] & 1) && (packet[3] & 0x70) == 0 && req->question.class_code == 1;
    size_t offset = req->question.end;
    if (!req->edns) {
        return offset == length;
    }
    // Only one OPT record is supported. Forward its options, but cache only plain EDNS.
    if (additional != 1 || length - offset < 11 || packet[offset] != 0 ||
        read16(packet + offset + 1) != 41 || read16(packet + offset + 9) != length - offset - 11) {
        return false;
    }
    uint16_t advertised = read16(packet + offset + 3);
    req->udp_limit = advertised < 512 ? 512 : advertised > DNS_QUERY_CAP ? DNS_QUERY_CAP : advertised;
    req->cacheable &= read32(packet + offset + 5) == 0 && read16(packet + offset + 9) == 0;
    for (size_t option = offset + 11; option < length;) {
        if (length - option < 4 || read16(packet + option + 2) > length - option - 4) {
            return false;
        }
        option += 4 + read16(packet + option + 2);
    }
    return true;
}

static bool resources(const uint8_t *packet, size_t length, size_t cursor, uint32_t age,
                      uint8_t *writable, uint32_t *minimum)
{
    const unsigned additional_start = (unsigned)read16(packet + 6) + read16(packet + 8);
    const unsigned records = additional_start + read16(packet + 10);
    bool opt_seen = false;
    char name[DNS_NAME_CAP];
    for (unsigned i = 0; i < records; ++i) {
        size_t n;
        if (!dns_decode_name(packet, length, cursor, name, &n)) {
            return false;
        }
        cursor += n;
        if (length - cursor < 10) {
            return false;
        }
        uint16_t type = read16(packet + cursor);
        uint32_t value = read32(packet + cursor + 4);
        uint16_t size = read16(packet + cursor + 8);
        if (size > length - cursor - 10) {
            return false;
        }
        if (type != 41) {
            if (writable) {
                write32(writable + cursor + 4, value > age ? value - age : 0);
            }
            if (minimum && value < *minimum) {
                *minimum = value;
            }
        } else {
            if (name[0] || i < additional_start || opt_seen || (minimum && ((value >> 16) || size))) return false;
            opt_seen = true;
        }
        cursor += 10 + size;
    }
    return cursor == length;
}

dns_reply_t dns_response_check(const uint8_t *packet, size_t length, const dns_request_t *req, uint16_t id)
{
    dns_question_t reply;
    if (length < 12 || length > DNS_RESPONSE_CAP || (packet[2] & 0xf8) != 0x80 ||
        !read_question(packet, length, &reply) || reply.id != id ||
        reply.type != req->question.type || reply.class_code != req->question.class_code ||
        reply.end != req->question.end || strcmp(reply.name, req->question.name) != 0) {
        return DNS_REPLY_REJECT;
    }
    if (packet[2] & 2) {
        return DNS_REPLY_TRUNCATED;
    }
    return resources(packet, length, reply.end, 0, NULL, NULL) ? DNS_REPLY_COMPLETE : DNS_REPLY_REJECT;
}

void dns_echo_request(uint8_t *response, const uint8_t *query, const dns_request_t *req)
{
    memcpy(response, query, 2);
    memcpy(response + 12, query + 12, req->question.end - 12);
}

size_t dns_build_reply(const uint8_t *query, const dns_request_t *req, uint8_t *response, uint8_t code, bool truncated)
{
    memcpy(response, query, req->question.end);
    response[2] = 0x80 | (query[2] & 1) | (truncated ? 2 : 0);
    response[3] = 0x80 | (query[3] & 0x10) | (code & 15);
    memset(response + 6, 0, 6);
    if (!req->edns) return req->question.end;
    response[11] = 1;
    uint8_t *opt = response + req->question.end;
    memset(opt, 0, 11);
    opt[2] = 41;
    opt[3] = (uint8_t)(req->udp_limit >> 8);
    opt[4] = (uint8_t)req->udp_limit;
    return req->question.end + 11;
}

uint32_t dns_response_cache_ttl(const uint8_t *packet, size_t length)
{
    dns_question_t reply;
    uint32_t ttl = 86400;
    if (!read_question(packet, length, &reply) || (packet[2] & 0xfa) != 0x80 ||
        (packet[3] & 0x0f) || read16(packet + 6) == 0 ||
        !resources(packet, length, reply.end, 0, NULL, &ttl)) {
        return 0;
    }
    return ttl;
}

bool dns_response_age(uint8_t *packet, size_t length, uint32_t seconds)
{
    dns_question_t reply;
    return read_question(packet, length, &reply)
        && resources(packet, length, reply.end, seconds, packet, NULL);
}

void dns_cache_clear(dns_cache_t *cache)
{
    for (size_t i = 0; i < cache->capacity; ++i) {
        cache->entries[i].size = 0;
    }
}

size_t dns_cache_count(dns_cache_t *cache, uint64_t now_ms)
{
    size_t count = 0;
    for (size_t i = 0; i < cache->capacity; ++i) {
        dns_cache_entry_t *entry = &cache->entries[i];
        if (entry->size && entry->expires_ms <= now_ms) {
            entry->size = 0;
        }
        count += entry->size != 0;
    }
    return count;
}

static bool cache_key(const dns_cache_entry_t *entry, const dns_request_t *req)
{
    return entry->edns == req->edns && entry->type == req->question.type &&
        entry->class_code == req->question.class_code && strcmp(entry->name, req->question.name) == 0;
}

void dns_cache_put(dns_cache_t *cache, const dns_request_t *req, const uint8_t *ans, size_t size, uint64_t now_ms)
{
    if (!req->cacheable || size > DNS_CACHE_PACKET_CAP || !cache->capacity) {
        return;
    }
    const uint32_t ttl = dns_response_cache_ttl(ans, size);
    if (!ttl) return;
    dns_cache_entry_t *chosen = NULL;
    for (size_t i = 0; i < cache->capacity; ++i) {
        dns_cache_entry_t *entry = &cache->entries[i];
        if (entry->size && cache_key(entry, req)) {
            chosen = entry;
            break;
        }
        if (!entry->size || entry->expires_ms <= now_ms) {
            if (!chosen || chosen->size) chosen = entry;
            entry->size = 0;
        } else if (!chosen || (chosen->size && entry->used_ms < chosen->used_ms)) {
            chosen = entry;
        }
    }
    strcpy(chosen->name, req->question.name);
    chosen->inserted_ms = chosen->used_ms = now_ms;
    chosen->expires_ms = now_ms + (uint64_t)ttl * 1000u;
    chosen->size = (uint16_t)size;
    chosen->edns = req->edns;
    chosen->type = req->question.type;
    chosen->class_code = req->question.class_code;
    memcpy(chosen->packet, ans, size);
}

size_t dns_cache_get(dns_cache_t *cache, const dns_request_t *req, const uint8_t *query, uint8_t *ans, uint64_t now_ms)
{
    if (!req->cacheable) return 0;
    for (size_t i = 0; i < cache->capacity; ++i) {
        dns_cache_entry_t *entry = &cache->entries[i];
        if (!entry->size || !cache_key(entry, req)) continue;
        if (entry->expires_ms <= now_ms || entry->size < req->question.end) {
            entry->size = 0;
            return 0;
        }
        memcpy(ans, entry->packet, entry->size);
        if (!dns_response_age(ans, entry->size, (uint32_t)((now_ms - entry->inserted_ms) / 1000))) {
            entry->size = 0;
            return 0;
        }
        dns_echo_request(ans, query, req);
        entry->used_ms = now_ms;
        return entry->size;
    }
    return 0;
}

static int compare_rule(const void *a, const void *b)
{
    const dns_rule_t *x = a, *y = b;
    const int order = strcmp(x->domain, y->domain);
    return order ? order : (int)x->suffix - (int)y->suffix;
}

dns_rule_result_t dns_rules_load(dns_rules_t *rules, const char *text, size_t len)
{
    rules->count = rules->bytes = 0;
    if (memchr(text, 0, len)) return DNS_RULE_INVALID;
    for (size_t cursor = 0; cursor < len;) {
        size_t begin = cursor;
        while (cursor < len && text[cursor] != '\n') ++cursor;
        size_t end = cursor;
        if (cursor < len) ++cursor;
        while (begin < end && (text[begin] == ' ' || text[begin] == '\t')) ++begin;
        while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r')) --end;
        if (begin == end || text[begin] == '#') continue;
        const bool suffix = end - begin >= 2 && text[begin] == '*' && text[begin + 1] == '.';
        begin += suffix ? 2 : 0;
        if (end - begin >= DNS_NAME_CAP + 1) return DNS_RULE_INVALID;
        char raw[DNS_NAME_CAP + 1], canonical[DNS_NAME_CAP];
        memcpy(raw, text + begin, end - begin);
        raw[end - begin] = 0;
        if (!dns_normalize(raw, canonical)) return DNS_RULE_INVALID;
        const size_t bytes = strlen(canonical) + 1;
        if (rules->count == rules->capacity || bytes > rules->bytes_capacity - rules->bytes) return DNS_RULE_LIMIT;
        char *address = rules->text + rules->bytes;
        memcpy(address, canonical, bytes);
        rules->items[rules->count++] = (dns_rule_t){.domain = address, .suffix = suffix};
        rules->bytes += bytes;
    }
    qsort(rules->items, rules->count, sizeof(*rules->items), compare_rule);
    size_t unique = 0;
    for (size_t i = 0; i < rules->count; ++i) {
        if (!unique || compare_rule(&rules->items[unique - 1], &rules->items[i])) {
            rules->items[unique++] = rules->items[i];
        }
    }
    rules->count = unique;
    return DNS_RULE_OK;
}

bool dns_rules_match(const dns_rules_t *rules, const char *name)
{
    if (!rules->count) return false;
    dns_rule_t key = {.domain = name, .suffix = false};
    if (bsearch(&key, rules->items, rules->count, sizeof(*rules->items), compare_rule)) return true;
    key.suffix = true;
    for (;;) {
        if (bsearch(&key, rules->items, rules->count, sizeof(*rules->items), compare_rule)) return true;
        const char *dot = strchr(key.domain, '.');
        if (!dot) return false;
        key.domain = dot + 1;
    }
}


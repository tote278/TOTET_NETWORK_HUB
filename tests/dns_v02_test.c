#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "dns_engine.h"

static const uint8_t query[] = {
    0x12,0x34, 1,0, 0,1, 0,0, 0,0, 0,0,
    3,'W','w','W', 4,'t','e','s','t', 0, 0,1, 0,1
};
static const uint8_t answer[] = {
    0x12,0x34, 0x81,0x80, 0,1, 0,1, 0,0, 0,0,
    3,'w','w','w', 4,'t','e','s','t', 0, 0,1, 0,1,
    0xc0,0x0c, 0,1, 0,1, 0,0,0,30, 0,4, 192,0,2,1
};

static void test_wire(void)
{
    dns_request_t request;
    assert(dns_request_parse(query, sizeof(query), &request));
    assert(request.udp_limit == 512 && request.cacheable);
    assert(strcmp(request.question.name, "www.test") == 0);
    uint8_t response[DNS_RESPONSE_CAP];
    memcpy(response, answer, sizeof(answer));
    assert(dns_response_check(response, sizeof(answer), &request, 0x1234) == DNS_REPLY_COMPLETE);
    assert(dns_response_cache_ttl(response, sizeof(answer)) == 30);
    assert(dns_response_age(response, sizeof(answer), 7));
    assert(response[35] == 23);
    dns_echo_request(response, query, &request);
    assert(memcmp(response + 12, query + 12, sizeof(query) - 12) == 0);
    response[1] = 0x35;
    assert(dns_response_check(response, sizeof(answer), &request, 0x1234) == DNS_REPLY_REJECT);
    response[1] = 0x34;
    response[36] = 0xff;
    assert(dns_response_check(response, sizeof(answer), &request, 0x1234) == DNS_REPLY_REJECT);
    memcpy(response, answer, sizeof(answer));
    response[2] |= 2;
    assert(dns_response_check(response, sizeof(query), &request, 0x1234) == DNS_REPLY_TRUNCATED);
    assert(dns_build_reply(query, &request, response, 3, false) == sizeof(query));
    assert((response[3] & 15) == 3 && response[7] == 0);
    uint8_t extension[sizeof(query) + 11] = {0};
    memcpy(extension, query, sizeof(query));
    extension[11] = 1;
    extension[sizeof(query) + 2] = 41;
    extension[sizeof(query) + 3] = 0x04;
    extension[sizeof(query) + 4] = 0xd0;
    assert(dns_request_parse(extension, sizeof(extension), &request));
    assert(request.udp_limit == DNS_QUERY_CAP && request.cacheable);
    assert(dns_build_reply(extension, &request, response, 3, false) == sizeof(extension));
    assert(response[11] == 1 && response[sizeof(query) + 2] == 41);
    extension[sizeof(query) + 7] = 0x80;
    assert(dns_request_parse(extension, sizeof(extension), &request));
    assert(!request.cacheable);

    // A resolver may return glue and an OPT in the same additional section.
    memcpy(response, answer, sizeof(answer));
    response[11] = 2;
    const uint8_t additional[] = {
        0xc0,0x0c, 0,1, 0,1, 0,0,0,30, 0,4, 192,0,2,2,
        0, 0,41, 4,208, 0,0,0,0, 0,0,
    };
    memcpy(response+sizeof(answer),additional,sizeof(additional));
    const size_t mixed_size=sizeof(answer)+sizeof(additional);
    assert(dns_response_check(response,mixed_size,&request,0x1234)==DNS_REPLY_COMPLETE);
    assert(dns_response_cache_ttl(response,mixed_size)==30);
    assert(dns_response_age(response,mixed_size,2));
    assert(response[35]==28 && response[sizeof(answer)+9]==28);
    const size_t opt_size=11;
    memcpy(response+mixed_size,response+mixed_size-opt_size,opt_size);
    response[11]=3;
    assert(dns_response_check(response,mixed_size+opt_size,&request,0x1234)==DNS_REPLY_REJECT);
    for (size_t i = 0; i < sizeof(query); ++i) {
        assert(!dns_request_parse(query, i, &request));
    }
}

static void test_cache(void)
{
    dns_cache_entry_t slots[2] = {0};
    dns_cache_t cache = {.entries = slots, .capacity = 2};
    dns_request_t request;
    assert(dns_request_parse(query, sizeof(query), &request));
    uint8_t result[DNS_RESPONSE_CAP];
    dns_cache_put(&cache, &request, answer, sizeof(answer), 1000);
    assert(dns_cache_get(&cache, &request, query, result, 3000) == sizeof(answer));
    assert(result[35] == 28 && result[13] == 'W');
    dns_request_t second = request, third = request;
    strcpy(second.question.name, "second.test");
    strcpy(third.question.name, "third.test");
    dns_cache_put(&cache, &second, answer, sizeof(answer), 4000);
    assert(dns_cache_get(&cache, &request, query, result, 5000) == sizeof(answer));
    dns_cache_put(&cache, &third, answer, sizeof(answer), 6000);
    assert(dns_cache_get(&cache, &second, query, result, 7000) == 0);
    assert(dns_cache_get(&cache, &request, query, result, 31000) == 0);
    dns_cache_clear(&cache);
    assert(dns_cache_count(&cache, 7000) == 0);
}

static void test_filter_transition(void)
{
    dns_cache_entry_t slot = {0};
    dns_cache_t cache = {.entries = &slot, .capacity = 1};
    dns_filter_epoch_t epoch = {0};
    dns_request_t request;
    uint8_t result[DNS_RESPONSE_CAP];
    assert(dns_request_parse(query, sizeof(query), &request));

    assert(dns_cache_sync_filter(&cache, &epoch, true, 0, 1000));
    assert(!dns_cache_sync_filter(&cache, &epoch, false, 0, 1001));
    dns_cache_put(&cache, &request, answer, sizeof(answer), 1001);
    unsigned pending = epoch.revision;
    assert(dns_cache_sync_filter(&cache, &epoch, true, 0, 1002));
    assert(dns_cache_get(&cache, &request, query, result, 1002) == 0);
    assert(epoch.revision != pending);
    assert(dns_filter_reply(false, true) == DNS_FILTER_BLOCK);

    assert(!dns_cache_sync_filter(&cache, &epoch, true, 2000, 1003));
    dns_cache_put(&cache, &request, answer, sizeof(answer), 1003);
    assert(!dns_cache_sync_filter(&cache, &epoch, true, 2000, 1999));
    assert(dns_cache_count(&cache, 1999) == 1);
    assert(dns_cache_sync_filter(&cache, &epoch, true, 2000, 2000));
    assert(dns_cache_count(&cache, 2000) == 0);
    assert(dns_filter_reply(true, false) == DNS_FILTER_RETRY);
    assert(dns_filter_reply(false, false) == DNS_FILTER_KEEP);
    assert(dns_filter_reply(true, true) == DNS_FILTER_KEEP);

    dns_cache_put(&cache, &request, answer, sizeof(answer), 2000);
    pending = epoch.revision;
    dns_cache_invalidate(&cache, &epoch);
    assert(dns_cache_count(&cache, 2000) == 0);
    assert(epoch.revision != pending);
}

static void test_rule_index(void)
{
    char storage[160];
    dns_rule_t entries[5];
    dns_rules_t rules = {.text = storage, .bytes_capacity = sizeof(storage), .items = entries, .capacity = 5};
    const char sample[] = "# comment\r\n*.Ads.Test\nexact.test\n*.ads.test\n";
    assert(dns_rules_load(&rules, sample, sizeof(sample) - 1) == DNS_RULE_OK);
    assert(rules.count == 2 && dns_rules_match(&rules, "x.ads.test"));
    assert(dns_rules_match(&rules, "ads.test"));
    assert(!dns_rules_match(&rules, "badads.test"));
    assert(dns_rules_match(&rules, "exact.test"));
    assert(!dns_rules_match(&rules, "www.exact.test"));
    assert(dns_rules_load(&rules, "bad..test", strlen("bad..test")) == DNS_RULE_INVALID);
}

static void test_fuzz(void)
{
    unsigned char packet[DNS_QUERY_CAP];
    uint32_t seed = 0x26c073d1;
    const size_t cases = 20000;
    for (size_t i = 0; i < cases; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const size_t n = i % 3 == 0 ? sizeof(answer) : (seed >> 16) % sizeof(packet);
        if (i % 3 == 0) memcpy(packet, answer, n);
        for (size_t j = 0; j < n; ++j) {
            seed = seed * 1664525u + 1013904223u;
            if (i % 3 != 0 || (seed & 15) == 0) packet[j] = seed >> 24;
        }
        dns_request_t req;
        (void)dns_request_parse(packet, n, &req);
        if (dns_request_parse(query, sizeof(query), &req)) {
            (void)dns_response_check(packet, n, &req, 0x1234);
        }
        (void)dns_response_cache_ttl(packet, n);
        (void)dns_response_age(packet, n, 1);
    }
    printf("PASS parser mutation harness (%zu inputs)\n", cases);
}

int main(void)
{
    test_wire();
    test_cache();
    test_filter_transition();
    test_rule_index();
    test_fuzz();
    puts("PASS DNS wire/cache/rules");
    return 0;
}


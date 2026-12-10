#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dns_compact.h"
#include "dns_engine.h"

typedef bool (*lookup_t)(const void *, const char *);

static uint64_t nanos(void)
{
    struct timespec now;
    assert(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint64_t)now.tv_sec * 1000000000u + now.tv_nsec;
}

static char *load(const char *path, size_t *length)
{
    FILE *input = fopen(path, "rb");
    assert(input && fseek(input, 0, SEEK_END) == 0);
    long size = ftell(input);
    assert(size >= 0 && fseek(input, 0, SEEK_SET) == 0);
    *length = (size_t)size;
    char *data = malloc(*length + 1);
    assert(data && fread(data, 1, *length, input) == *length);
    fclose(input);
    data[*length] = 0;
    return data;
}

static int compare(const void *a, const void *b)
{
    uint64_t left = *(const uint64_t *)a, right = *(const uint64_t *)b;
    return (left > right) - (left < right);
}

static bool plain_match(const void *rules, const char *domain) { return dns_rules_match(rules, domain); }
static bool compact_match(const void *rules, const char *domain) { return dns_compact_match(rules, domain); }

static void measure(lookup_t search, const void *index, char **queries, size_t count,
                    size_t bytes, size_t flash, uint64_t import_ns)
{
    uint64_t *times = calloc(count, sizeof(*times));
    assert(times);
    size_t false_pos = 0, false_neg = 0;
    const uint64_t start = nanos();
    for (size_t i = 0; i < count; ++i) {
        const uint64_t now = nanos();
        bool actual = search(index, queries[i] + (queries[i][0] == 'h' ? 4 : 5));
        times[i] = nanos() - now;
        bool expected = queries[i][0] == 'h';
        false_pos += actual && !expected;
        false_neg += !actual && expected;
    }
    const uint64_t elapsed = nanos() - start;
    qsort(times, count, sizeof(*times), compare);
    printf("{\"index_bytes\":%zu,\"stored_bytes\":%zu,\"import_ns\":%llu,"
           "\"p50_ns\":%llu,\"p95_ns\":%llu,\"p99_ns\":%llu,\"queries_per_second\":%.0f,"
           "\"false_positive\":%zu,\"false_negative\":%zu}",
           bytes, flash, (unsigned long long)import_ns, (unsigned long long)times[count * 50 / 100],
           (unsigned long long)times[count * 95 / 100], (unsigned long long)times[count * 99 / 100],
           (double)count * 1e9 / elapsed, false_pos, false_neg);
    assert(!false_pos && !false_neg);
    free(times);
}

int main(int argc, char **argv)
{
    assert(argc == 4);
    size_t source_size, compact_size, query_size;
    char *source = load(argv[1], &source_size);
    char *blob = load(argv[2], &compact_size);
    char *samples = load(argv[3], &query_size);
    size_t expected = 0, count = 0;
    for (size_t i = 0; i < source_size; ++i) expected += source[i] == '\n';
    for (size_t i = 0; i < query_size; ++i) count += samples[i] == '\n';
    assert(count);
    char **queries = malloc(count * sizeof(*queries));
    dns_rules_t baseline = {.items = calloc(expected, sizeof(dns_rule_t)), .capacity = expected,
                            .text = malloc(source_size + 1), .bytes_capacity = source_size + 1};
    assert(baseline.items && baseline.text && queries);
    size_t query = 0;
    queries[query++] = samples;
    for (size_t pos = 0; pos < query_size; ++pos) {
        if (samples[pos] != '\n') continue;
        samples[pos] = 0;
        if (pos + 1 < query_size) queries[query++] = samples + pos + 1;
    }
    assert(query == count);
    uint64_t start = nanos();
    assert(dns_rules_load(&baseline, source, source_size) == DNS_RULE_OK);
    const uint64_t baseline_ns = nanos() - start;
    dns_compact_t compressed;
    start = nanos();
    assert(dns_compact_open(&compressed, (const uint8_t *)blob, compact_size));
    const uint64_t compact_ns = nanos() - start;
    assert(baseline.count == compressed.count && baseline.count == expected);
    printf("{\"domains\":%zu,\"queries\":%zu,\"baseline\":", expected, count);
    measure(plain_match, &baseline, queries, count, baseline.bytes_capacity + expected * sizeof(dns_rule_t),
            source_size, baseline_ns);
    fputs(",\"compact\":", stdout);
    measure(compact_match, &compressed, queries, count, compact_size, compact_size, compact_ns);
    puts("}");
    free(queries);
    free(baseline.items);
    free(baseline.text);
    free(source);
    free(blob);
    free(samples);
}


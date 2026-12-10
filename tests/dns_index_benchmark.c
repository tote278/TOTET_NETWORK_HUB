#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dns_engine.h"

static uint64_t nanos(void)
{
    struct timespec now;
    assert(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint64_t)now.tv_sec * 1000000000u + now.tv_nsec;
}

static char *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    assert(f);
    assert(fseek(f, 0, SEEK_END) == 0);
    long length = ftell(f);
    assert(length > 0 && fseek(f, 0, SEEK_SET) == 0);
    *size = (size_t)length;
    char *data = malloc(*size + 1);
    assert(data && fread(data, 1, *size, f) == *size);
    data[*size] = 0;
    fclose(f);
    return data;
}

static int compare_times(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    size_t size, query_len;
    char *input = read_all(argv[1], &size);
    char *query_text = read_all(argv[2], &query_len);
    size_t rule_count = 0, query_count = 0;
    for (size_t i = 0; i < size; ++i) rule_count += input[i] == '\n';
    for (size_t i = 0; i < query_len; ++i) query_count += query_text[i] == '\n';
    dns_rules_t rules = {.text = malloc(size + 1), .items = malloc(rule_count * sizeof(dns_rule_t)),
                         .capacity = rule_count, .bytes_capacity = size + 1};
    char **queries = calloc(query_count, sizeof(char *));
    assert(rules.text && rules.items && queries);
    for (size_t i = 0, idx = 0; i < query_len; ++i) {
        if (query_text[i] == '\n') query_text[i] = 0;
        else if (!i || !query_text[i - 1]) queries[idx++] = &query_text[i];
    }
    const uint64_t start = nanos();
    assert(dns_rules_load(&rules, input, size) == DNS_RULE_OK);
    const uint64_t build = nanos() - start;
    uint64_t runs[5];
    size_t hits = 0;
    for (size_t r = 0; r < sizeof(runs) / sizeof(runs[0]); ++r) {
        hits = 0;
        const uint64_t before = nanos();
        for (size_t i = 0; i < query_count; ++i) hits += dns_rules_match(&rules, queries[i]);
        runs[r] = (nanos() - before) / query_count;
    }
    assert(hits >= query_count / 2 && hits <= query_count);
    qsort(runs, 5, sizeof(runs[0]), compare_times);
    printf("{\"domains\":%zu,\"queries_per_run\":%zu,\"runs\":5,\"hits\":%zu,"
           "\"median_ns_per_query\":%llu,\"build_ns\":%llu,\"host_index_allocated_bytes\":%zu}\n",
           rules.count, query_count, hits, (unsigned long long)runs[2], (unsigned long long)build,
           rules.bytes_capacity + rules.capacity * sizeof(dns_rule_t));
    free(queries);
    free(rules.items);
    free(rules.text);
    free(query_text);
    free(input);
}


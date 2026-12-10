#pragma once
#include <stdint.h>

enum { DNS_PERF_BUCKETS = 27 };

typedef struct {
    uint32_t count;
    uint32_t max_us;
    uint32_t buckets[DNS_PERF_BUCKETS];
} dns_perf_histogram_t;

void dns_perf_observe(dns_perf_histogram_t *histogram, uint64_t micros);
uint32_t dns_perf_percentile(const dns_perf_histogram_t *histogram, unsigned percent);

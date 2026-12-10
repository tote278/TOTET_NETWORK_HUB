#include "dns_perf.h"

static const uint32_t limits[DNS_PERF_BUCKETS] = {
    10, 20, 40, 80, 160, 320, 640, 1250, 2500, 4000, 6000, 8000, 10000, 12000, 16000, 20000,
    25000, 30000, 40000, 60000, 90000, 125000, 250000, 500000, 1000000, 2000000, UINT32_MAX,
};

void dns_perf_observe(dns_perf_histogram_t *histogram, uint64_t micros)
{
    if (histogram->count == UINT32_MAX) return;
    const uint32_t value = micros > UINT32_MAX ? UINT32_MAX : (uint32_t)micros;
    unsigned first = 0, last = DNS_PERF_BUCKETS - 1;
    while (first < last) {
        const unsigned middle = (first + last) / 2;
        if (limits[middle] < value) first = middle + 1;
        else last = middle;
    }
    ++histogram->count;
    ++histogram->buckets[first];
    if (histogram->max_us < value) histogram->max_us = value;
}

uint32_t dns_perf_percentile(const dns_perf_histogram_t *histogram, unsigned percent)
{
    if (!histogram->count || !percent || percent > 100) return 0;
    const uint32_t rank = ((uint64_t)histogram->count * percent + 99) / 100;
    uint32_t accumulated = 0;
    for (unsigned i = 0; i < DNS_PERF_BUCKETS; ++i) {
        accumulated += histogram->buckets[i];
        if (accumulated >= rank) return limits[i] < histogram->max_us ? limits[i] : histogram->max_us;
    }
    return histogram->max_us;
}

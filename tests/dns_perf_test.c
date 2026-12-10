#include "dns_perf.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    dns_perf_histogram_t h = {0};
    assert(dns_perf_percentile(&h, 95) == 0);
    for (unsigned i = 0; i < 93; ++i) dns_perf_observe(&h, 3999);
    dns_perf_observe(&h, 8001);
    dns_perf_observe(&h, 11800);
    for (unsigned i = 0; i < 4; ++i) dns_perf_observe(&h, 17200);
    dns_perf_observe(&h, UINT64_C(5000000000));
    assert(h.count == 100);
    assert(dns_perf_percentile(&h, 50) == 4000);
    assert(dns_perf_percentile(&h, 95) == 12000);
    assert(dns_perf_percentile(&h, 99) == 20000);
    assert(dns_perf_percentile(&h, 100) == UINT32_MAX);
    assert(h.max_us == UINT32_MAX);
    puts("PASS DNS performance histogram percentile ranks and overflow ceiling");
}

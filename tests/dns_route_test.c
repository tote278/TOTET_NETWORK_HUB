#include <arpa/inet.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "dns_route.h"

int main(void)
{
    const uint32_t hub = inet_addr("192.168.4.20"), router = inet_addr("192.168.4.1");
    const uint32_t approved = inet_addr("192.168.4.30");
    dns_endpoint_t usable[DNS_ROUTE_CAP];
    const uint32_t dhcp[DNS_ROUTE_CAP] = {hub, router};
    bool loop;
    assert(dns_route_select(dhcp, hub, router, usable, &loop) == 0 && loop);
    assert(dns_route_select(dhcp, hub, approved, usable, &loop) == 1 && loop);
    assert(usable[0].address == router && usable[0].port == 53);
    const uint32_t two[DNS_ROUTE_CAP] = {router, approved};
    const uint32_t empty[DNS_ROUTE_CAP] = {0};
    uint8_t probe[DNS_QUERY_CAP];
    const size_t n = dns_health_question(probe);
    const uint8_t expected[] = {0,0,1,0,0,1,0,0,0,0,0,0,7,'e','x','a','m','p','l','e',3,'c','o','m',0,0,1,0,1};
    assert(n == sizeof(expected) && memcmp(probe, expected, n) == 0);
    assert(dns_health_due(false, two, 0, 0));
    assert(!dns_health_due(true, two, 30000, 30000));
    assert(!dns_health_due(false, two, 29999, 30000));
    assert(dns_health_due(false, two, 30000, 30000));
    assert(!dns_health_due(false, empty, 30000, 0));
    assert(dns_route_requires_sync(two, two, empty));
    assert(!dns_route_requires_sync(two, two, two));
    assert(dns_route_requires_sync(two, empty, two));
    assert(dns_route_select(two, hub, router, usable, &loop) == 1 && loop);
    assert(usable[0].address == approved);
    assert(dns_route_select(two, hub, inet_addr("192.168.4.15"), usable, &loop) == 2 && !loop);
    const uint32_t bad[DNS_ROUTE_CAP] = {inet_addr("239.1.1.1"), inet_addr("127.0.0.1")};
    assert(dns_route_select(bad, hub, approved, usable, &loop) == 0 && !loop);
    const dns_question_t sent = {.id = 0x1111, .type = 1, .class_code = 1, .name = "example.test"};
    dns_question_t repeated = sent;
    repeated.id = 0xabcd;
    assert(dns_route_reentered(two, DNS_ROUTE_CAP, &sent, router, &repeated));
    assert(!dns_route_reentered(two, DNS_ROUTE_CAP, &sent, hub, &repeated));
    repeated.type = 28;
    assert(!dns_route_reentered(two, DNS_ROUTE_CAP, &sent, router, &repeated));
    puts("PASS direct and indirect DNS loop policy, source exclusion and eligible failover");
}


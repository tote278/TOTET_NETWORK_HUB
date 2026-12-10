#include "dns_route.h"
#include <string.h>
#ifdef ESP_PLATFORM
#include "lwip/sockets.h"
#else
#include <arpa/inet.h>
#endif

bool dns_upstream_eligible(uint32_t address)
{
    const uint32_t first = ntohl(address) >> 24;
    return first && first != 127 && first < 224;
}

bool dns_route_requires_sync(const uint32_t desired[DNS_ROUTE_CAP], const uint32_t listener[DNS_ROUTE_CAP],
                             const uint32_t published[DNS_ROUTE_CAP])
{
    const size_t bytes = DNS_ROUTE_CAP * sizeof(uint32_t);
    return memcmp(desired, listener, bytes) || memcmp(desired, published, bytes);
}

unsigned dns_route_select(const uint32_t addresses[DNS_ROUTE_CAP], uint32_t local, uint32_t client,
                          dns_endpoint_t available[DNS_ROUTE_CAP], bool *loop)
{
    unsigned used = 0;
    *loop = false;
    for (unsigned i = 0; i < DNS_ROUTE_CAP; ++i) {
        const uint32_t ip = addresses[i];
        if (!dns_upstream_eligible(ip)) continue;
        if (ip == local || ip == client) {
            *loop = true;
            continue;
        }
        if (!used || available[0].address != ip) {
            available[used++] = (dns_endpoint_t){.address = ip, .port = 53};
        }
    }
    return used;
}

bool dns_route_reentered(const uint32_t *addresses, unsigned count, const dns_question_t *sent,
                         uint32_t source, const dns_question_t *received)
{
    if (!sent || sent->type != received->type || sent->class_code != received->class_code ||
        strcmp(sent->name, received->name)) return false;
    for (unsigned i = 0; i < count; ++i) {
        if (source == addresses[i]) return true;
    }
    return false;
}


#pragma once
#include "dns_transport.h"

#define DNS_ROUTE_CAP 2

size_t dns_health_question(uint8_t query[DNS_QUERY_CAP]);
bool dns_health_due(bool online, const uint32_t addresses[DNS_ROUTE_CAP], uint64_t now, uint64_t due);
bool dns_upstream_eligible(uint32_t address);
bool dns_route_requires_sync(const uint32_t desired[DNS_ROUTE_CAP], const uint32_t listener[DNS_ROUTE_CAP],
                             const uint32_t published[DNS_ROUTE_CAP]);
unsigned dns_route_select(const uint32_t addresses[DNS_ROUTE_CAP], uint32_t local, uint32_t client,
                          dns_endpoint_t available[DNS_ROUTE_CAP], bool *loop);
bool dns_route_reentered(const uint32_t *addresses, unsigned count, const dns_question_t *sent,
                         uint32_t source, const dns_question_t *received);


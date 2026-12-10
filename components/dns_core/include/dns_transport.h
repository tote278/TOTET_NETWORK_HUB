#pragma once
#include "dns_engine.h"

typedef struct {
    uint32_t address; // IPv4, network byte order
    uint16_t port;    // host byte order
} dns_endpoint_t;

typedef struct {
    size_t size;
    unsigned endpoint;
    bool used_tcp;
    bool truncated;
} dns_exchange_t;

typedef uint64_t (*dns_clock_t)(void);

dns_exchange_t dns_exchange(const dns_endpoint_t *servers, unsigned count, uint32_t bind_ip,
                            const uint8_t *query, size_t query_len, const dns_request_t *req,
                            uint16_t upstream_id, uint8_t *answer, uint32_t timeout_ms, dns_clock_t now);
size_t dns_stream_read(int fd, uint8_t *packet, size_t limit, uint64_t deadline, dns_clock_t now);
bool dns_stream_write(int fd, const uint8_t *packet, size_t len, uint64_t deadline, dns_clock_t now);
bool dns_socket_nonblocking(int fd);


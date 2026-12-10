#ifndef ESP_PLATFORM
#define _POSIX_C_SOURCE 200809L
#endif
#include "dns_transport.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#ifdef ESP_PLATFORM
#include "lwip/sockets.h"
#else
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#endif

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

bool dns_socket_nonblocking(int fd)
{
    // lwIP implements F_GETFL/F_SETFL with O_NONBLOCK.
    const int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static struct sockaddr_in socket_address(uint32_t address, uint16_t port)
{
    return (struct sockaddr_in){.sin_family = AF_INET, .sin_addr.s_addr = address, .sin_port = htons(port)};
}

static bool wait_fd(int fd, bool writeable, uint64_t deadline, dns_clock_t now)
{
    if (fd < 0 || fd >= FD_SETSIZE) return false;
    for (;;) {
        const uint64_t current = now();
        if (current >= deadline) return false;
        const uint64_t remaining = deadline - current;
        struct timeval timeout = {.tv_sec = (long)(remaining / 1000), .tv_usec = (long)(remaining % 1000) * 1000};
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(fd, &ready);
        const int result = select(fd + 1, writeable ? NULL : &ready, writeable ? &ready : NULL, NULL, &timeout);
        if (result < 0 && errno == EINTR) continue;
        return result > 0;
    }
}

static bool stream_bytes(int fd, uint8_t *input, const uint8_t *output, size_t len, uint64_t deadline, dns_clock_t now)
{
    for (size_t done = 0; done < len;) {
        if (!wait_fd(fd, output != NULL, deadline, now)) return false;
        const ssize_t n = output ? send(fd, output + done, len - done, MSG_NOSIGNAL)
                                 : recv(fd, input + done, len - done, 0);
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) continue;
        if (n <= 0) return false;
        done += (size_t)n;
    }
    return true;
}

size_t dns_stream_read(int fd, uint8_t *packet, size_t limit, uint64_t deadline, dns_clock_t now)
{
    uint8_t header[2];
    if (!stream_bytes(fd, header, NULL, sizeof(header), deadline, now)) return 0;
    size_t len = ((size_t)header[0] << 8) | header[1];
    return len && len <= limit && stream_bytes(fd, packet, NULL, len, deadline, now) ? len : 0;
}

bool dns_stream_write(int fd, const uint8_t *packet, size_t len, uint64_t deadline, dns_clock_t now)
{
    if (!len || len > UINT16_MAX) return false;
    const uint8_t header[2] = {(uint8_t)(len >> 8), (uint8_t)len};
    return stream_bytes(fd, NULL, header, sizeof(header), deadline, now) &&
           stream_bytes(fd, NULL, packet, len, deadline, now);
}

static int upstream_socket(const dns_endpoint_t *server, uint32_t bind_ip, int kind,
                           uint64_t deadline, dns_clock_t now)
{
    int fd = socket(AF_INET, kind, 0);
    if (fd < 0) return -1;
    const struct sockaddr_in from = socket_address(bind_ip, 0), to = socket_address(server->address, server->port);
    if (dns_socket_nonblocking(fd) &&
        (!bind_ip || bind(fd, (const struct sockaddr *)&from, sizeof(from)) == 0)) {
        if (connect(fd, (const struct sockaddr *)&to, sizeof(to)) == 0) return fd;
        if (errno == EINPROGRESS && wait_fd(fd, true, deadline, now)) {
            int socket_error = 0;
            socklen_t length = sizeof(socket_error);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &socket_error, &length) == 0 && socket_error == 0) return fd;
        }
    }
    close(fd);
    return -1;
}

static bool retry_rcode(const uint8_t *answer)
{
    const uint8_t rcode = answer[3] & 15;
    return rcode == 2 || rcode == 5;
}

static size_t try_tcp(const dns_endpoint_t *server, uint32_t bind_ip,
                      const uint8_t *query, size_t len, const dns_request_t *req,
                      uint16_t id, uint8_t *answer, uint64_t deadline, dns_clock_t now)
{
    const int fd = upstream_socket(server, bind_ip, SOCK_STREAM, deadline, now);
    if (fd < 0) return 0;
    const size_t size = dns_stream_write(fd, query, len, deadline, now)
                      ? dns_stream_read(fd, answer, DNS_RESPONSE_CAP, deadline, now) : 0;
    close(fd);
    return size && dns_response_check(answer, size, req, id) == DNS_REPLY_COMPLETE && !retry_rcode(answer) ? size : 0;
}

dns_exchange_t dns_exchange(const dns_endpoint_t *servers, unsigned count, uint32_t bind_ip,
                            const uint8_t *query, size_t query_len, const dns_request_t *req,
                            uint16_t upstream_id, uint8_t *answer, uint32_t timeout_ms, dns_clock_t now)
{
    dns_exchange_t result = {0};
    if (query_len < 12 || query_len > DNS_QUERY_CAP) return result;
    uint8_t outbound[DNS_QUERY_CAP];
    memcpy(outbound, query, query_len);
    outbound[0] = upstream_id >> 8;
    outbound[1] = upstream_id;
    for (unsigned server = 0; server < count; ++server) {
        const uint64_t deadline = now() + timeout_ms;
        const int fd = upstream_socket(&servers[server], bind_ip, SOCK_DGRAM, deadline, now);
        if (fd < 0) continue;
        bool truncated = false;
        if (send(fd, outbound, query_len, 0) == (ssize_t)query_len) {
            while (wait_fd(fd, false, deadline, now)) {
                // A full buffer could be a leading fragment of an oversized UDP datagram.
                const ssize_t size = recv(fd, answer, DNS_RESPONSE_CAP, 0);
                if (size <= 0) break;
                if (size == DNS_RESPONSE_CAP) continue;
                const dns_reply_t type = dns_response_check(answer, (size_t)size, req, upstream_id);
                if (type == DNS_REPLY_REJECT) continue;
                truncated = type == DNS_REPLY_TRUNCATED;
                if (type == DNS_REPLY_COMPLETE && !retry_rcode(answer)) {
                    result = (dns_exchange_t){.size = (size_t)size, .endpoint = server};
                }
                break;
            }
        }
        close(fd);
        if (result.size) break;
        if (truncated) {
            const size_t size = try_tcp(&servers[server], bind_ip, outbound, query_len, req, upstream_id,
                                        answer, now() + timeout_ms, now);
            if (size) {
                result = (dns_exchange_t){.size = size, .endpoint = server, .used_tcp = true};
                break;
            }
            result.truncated = true;
        }
    }
    if (result.size) dns_echo_request(answer, query, req);
    return result;
}


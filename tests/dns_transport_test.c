#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "dns_transport.h"

static const uint8_t question[] = {1,2,1,0,0,1,0,0,0,0,0,0,3,'w','w','w',4,'t','e','s','t',0,0,1,0,1};

static uint64_t now_ms(void)
{
    struct timespec now;
    assert(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

static int local_socket(int type, uint16_t port, struct sockaddr_in *address)
{
    int fd = socket(AF_INET, type, 0);
    assert(fd >= 0);
    *address = (struct sockaddr_in){.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
                                   .sin_port = htons(port)};
    assert(bind(fd, (struct sockaddr *)address, sizeof(*address)) == 0);
    socklen_t len = sizeof(*address);
    assert(getsockname(fd, (struct sockaddr *)address, &len) == 0);
    return fd;
}

typedef struct {
    int udp;
    int tcp;
    unsigned rounds;
} stub_t;

static void *upstream(void *arg)
{
    const stub_t *stub = arg;
    for (unsigned n = 0; n < stub->rounds; ++n) {
        uint8_t packet[DNS_RESPONSE_CAP];
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        int len = recvfrom(stub->udp, packet, sizeof(packet), 0, (struct sockaddr *)&peer, &peer_len);
        assert(len == sizeof(question));
        dns_request_t req;
        assert(dns_request_parse(packet, len, &req));
        uint8_t id = packet[1];
        packet[2] = stub->tcp >= 0 ? 0x83 : 0x81;
        packet[3] = 0x80;
        packet[1] ^= 1;  // A response for a different transaction must not be accepted.
        assert(sendto(stub->udp, packet, len, 0, (struct sockaddr *)&peer, peer_len) == len);
        packet[1] = id;
        assert(sendto(stub->udp, packet, len, 0, (struct sockaddr *)&peer, peer_len) == len);
        if (stub->tcp >= 0) {
            const int conn = accept(stub->tcp, NULL, NULL);
            assert(conn >= 0 && dns_socket_nonblocking(conn));
            size_t nr = dns_stream_read(conn, packet, sizeof(packet), now_ms() + 2000, now_ms);
            assert(nr == sizeof(question) && packet[1] == id);
            packet[2] = 0x81;
            packet[3] = 0x80;
            assert(dns_stream_write(conn, packet, nr, now_ms() + 2000, now_ms));
            close(conn);
        }
    }
    return NULL;
}

typedef struct {
    dns_endpoint_t endpoints[2];
    unsigned index;
} client_t;

static void *client(void *arg)
{
    const client_t *client = arg;
    dns_request_t req;
    assert(dns_request_parse(question, sizeof(question), &req));
    uint8_t reply[DNS_RESPONSE_CAP];
    dns_exchange_t result = dns_exchange(client->endpoints, 2, htonl(INADDR_LOOPBACK), question,
        sizeof(question), &req, (uint16_t)(0x8fab + client->index), reply, 150, now_ms);
    assert(result.size == sizeof(question) && result.endpoint == 1 && result.used_tcp);
    assert(reply[0] == question[0] && reply[1] == question[1] && (reply[2] & 2) == 0);
    return NULL;
}

int main(void)
{
    struct sockaddr_in first, second, stream;
    int silent = local_socket(SOCK_DGRAM, 0, &first);
    stub_t stub = {.udp = local_socket(SOCK_DGRAM, 0, &second), .rounds = 3};
    stub.tcp = local_socket(SOCK_STREAM, ntohs(second.sin_port), &stream);
    assert(listen(stub.tcp, 4) == 0);
    pthread_t upstream_thread, clients[3];
    assert(pthread_create(&upstream_thread, NULL, upstream, &stub) == 0);
    client_t jobs[3];
    for (unsigned i = 0; i < 3; ++i) {
        jobs[i] = (client_t){.endpoints = {{first.sin_addr.s_addr, ntohs(first.sin_port)},
                                         {second.sin_addr.s_addr, ntohs(second.sin_port)}}, .index = i};
        assert(pthread_create(&clients[i], NULL, client, &jobs[i]) == 0);
    }
    for (unsigned i = 0; i < 3; ++i) assert(pthread_join(clients[i], NULL) == 0);
    assert(pthread_join(upstream_thread, NULL) == 0);
    close(stub.tcp);
    close(stub.udp);

    dns_request_t req;
    uint8_t buffer[DNS_RESPONSE_CAP];
    assert(dns_request_parse(question, sizeof(question), &req));
    const uint64_t start = now_ms();
    dns_exchange_t result = dns_exchange(jobs[0].endpoints, 1, htonl(INADDR_LOOPBACK), question,
        sizeof(question), &req, 999, buffer, 60, now_ms);
    assert(result.size == 0 && now_ms() - start >= 50);
    close(silent);
    // Read a partial TCP frame and enforce the same deadline across its body.
    int pair[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    const uint8_t partial[] = {0, 20, 1};
    assert(write(pair[0], partial, sizeof(partial)) == sizeof(partial));
    assert(dns_socket_nonblocking(pair[1]));
    assert(dns_stream_read(pair[1], buffer, sizeof(buffer), now_ms() + 20, now_ms) == 0);
    close(pair[0]);
    close(pair[1]);
    puts("PASS loopback DNS failover, TCP fallback, wrong ID rejection, 3 clients, upstream and partial TCP timeout");
    return 0;
}


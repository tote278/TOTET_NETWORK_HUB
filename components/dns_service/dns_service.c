#include "dns_service.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "dns_policy.h"
#include "dns_perf.h"
#include "dns_transport.h"
#include "dns_route.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "wifi_manager.h"

#define WORKERS 3
#define QUEUE_SIZE 4
#define LOGS 32
#define TOP 16
#define CLIENTS 24
#define HOURS 24
#define DNS_PORT 53
#define ATTEMPT_MS 450
#define TCP_IN_MS 1000

typedef enum { ALLOWED, BLOCKED, CACHED, UPSTREAM_ERROR, TRUNCATED, POLICY_CHANGED } outcome_t;
static const char *const outcome_names[] = {
    "allowed", "blocked", "cached", "upstream_error", "truncated", "policy_changed",
};

typedef struct {
    unsigned generation;
    bool health_probe;
    int connection;
    uint64_t received_us;
    uint16_t length;
    struct sockaddr_in peer;
    uint8_t query[DNS_QUERY_CAP + 1];
} job_t;

typedef struct {
    job_t job;
    uint8_t answer[DNS_RESPONSE_CAP];
    const dns_question_t *forwarding_question;
    uint32_t attempted[DNS_ROUTE_CAP];
    unsigned attempted_count;
    unsigned forwarding_generation;
    bool reflected;
} worker_data_t;

typedef struct {
    char domain[DNS_NAME_CAP];
    uint32_t ip, uptime_s;
    int latency;
    uint16_t type;
    outcome_t result;
} log_t;

typedef struct {
    unsigned hour;
    uint32_t total, allowed, blocked;
} bucket_t;

typedef struct {
    char domain[DNS_NAME_CAP];
    uint32_t count;
} domain_count_t;

typedef struct {
    uint32_t ip, count, blocked;
} client_t;

typedef struct {
    uint32_t total, blocked, hits, errors, truncated, malformed, dropped, untracked;
    int latency;
    unsigned upstream;  // 0: unknown, 1: online, 2: unreachable, 3: degraded, 4: loop
    uint32_t forwarding_loops, upstream_sample_sequence;
    bool sampled_by_probe;
    bool listening, enabled, logging;
    uint64_t pause_until;
    uint32_t upstream_ip;
    bucket_t hours[HOURS];
    domain_count_t top[TOP];
    client_t clients[CLIENTS];
    size_t log_count, log_head;
    log_t logs[LOGS];
} metrics_t;

static metrics_t *state;
static dns_cache_t cache;
static dns_filter_epoch_t filter_epoch;
static QueueHandle_t jobs;
static SemaphoreHandle_t data_lock;
static wifi_dns_network_t network;
static unsigned generation;
static int udp_listener = -1;
static bool available;
static worker_data_t *worker_buffers;
static TaskHandle_t worker_tasks[WORKERS], listener_task;
static uint32_t manual_upstreams[DNS_ROUTE_CAP];

typedef enum {
    PERF_TOTAL, PERF_QUEUE, PERF_TCP_READ, PERF_MUTEX, PERF_POLICY, PERF_CACHE, PERF_UPSTREAM, PERF_WRITE,
    PERF_STAGES,
} perf_stage_t;
enum { PERF_CACHED, PERF_BLOCKED, PERF_OTHER, PERF_GROUPS };
static const char *const stage_names[] = {
    "receive_to_send", "queue", "tcp_read", "data_mutex_wait", "policy_lookup", "cache", "upstream", "socket_write",
};

typedef struct {
    uint64_t elapsed[PERF_STAGES];
    unsigned stages;
} perf_trace_t;

typedef struct {
    dns_perf_histogram_t stages[PERF_STAGES];
    uint32_t write_failures;
} perf_group_t;

static perf_group_t performance[2][PERF_GROUPS];
static portMUX_TYPE performance_lock = portMUX_INITIALIZER_UNLOCKED;

static uint64_t now_us(void) { return (uint64_t)esp_timer_get_time(); }

static void elapsed_since(perf_trace_t *trace, perf_stage_t stage, uint64_t start)
{
    trace->elapsed[stage] += now_us() - start;
    trace->stages |= 1u << stage;
}

static uint64_t now_ms(void) { return (uint64_t)esp_timer_get_time() / 1000; }
static void lock(void) { xSemaphoreTake(data_lock, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(data_lock); }

static void timed_lock(perf_trace_t *trace)
{
    const uint64_t start = now_us();
    lock();
    elapsed_since(trace, PERF_MUTEX, start);
}

static bool timed_policy(perf_trace_t *trace, const char *name)
{
    const uint64_t start = now_us();
    const bool blocked = dns_policy_blocks(name);
    elapsed_since(trace, PERF_POLICY, start);
    return blocked;
}

static void record_performance(bool tcp, outcome_t outcome, const perf_trace_t *trace, bool written)
{
    const unsigned group = outcome == CACHED ? PERF_CACHED : outcome == BLOCKED ? PERF_BLOCKED : PERF_OTHER;
    perf_group_t *row = &performance[tcp][group];
    portENTER_CRITICAL(&performance_lock);
    for (unsigned stage = 0; stage < PERF_STAGES; ++stage) {
        if (trace->stages & (1u << stage)) dns_perf_observe(&row->stages[stage], trace->elapsed[stage]);
    }
    if (!written && row->write_failures < UINT32_MAX) ++row->write_failures;
    portEXIT_CRITICAL(&performance_lock);
}

static bool filtering_locked(uint64_t now)
{
    return dns_cache_sync_filter(&cache, &filter_epoch, state->enabled, state->pause_until, now);
}

static void clear_history(void)
{
    state->log_count = state->log_head = 0;
    state->untracked = 0;
    memset(state->top, 0, sizeof(state->top));
    memset(state->clients, 0, sizeof(state->clients));
    memset(state->logs, 0, sizeof(state->logs));
}

bool dns_service_available(void) { return available; }

bool dns_service_totals(uint32_t *total, uint32_t *blocked)
{
    if (!available) return false;
    lock();
    *total = state->total;
    *blocked = state->blocked;
    unlock();
    return true;
}

size_t dns_service_stack_min_bytes(void)
{
    if (!available) return 0;
    size_t lowest = uxTaskGetStackHighWaterMark(listener_task);
    for (unsigned i = 0; i < WORKERS; ++i) {
        const size_t watermark = uxTaskGetStackHighWaterMark(worker_tasks[i]);
        if (watermark < lowest) lowest = watermark;
    }
    return lowest;
}

void dns_service_configure(bool enabled, bool logging)
{
    lock();
    const uint64_t now = now_ms();
    filtering_locked(now);
    state->enabled = enabled;
    if (!enabled) state->pause_until = 0;
    filtering_locked(now);
    if (!logging && state->logging) clear_history();
    state->logging = logging;
    unlock();
}

void dns_service_pause(uint32_t seconds)
{
    lock();
    const uint64_t now = now_ms();
    filtering_locked(now);
    state->pause_until = seconds ? now + (uint64_t)seconds * 1000u : 0;
    filtering_locked(now);
    unlock();
}

void dns_service_clear_cache(void)
{
    lock();
    dns_cache_invalidate(&cache, &filter_epoch);
    unlock();
}

static void count_domain(const char *name)
{
    for (unsigned i = 0; i < TOP; ++i) {
        domain_count_t *row = &state->top[i];
        if (!row->count || strcmp(row->domain, name) == 0) {
            if (!row->count) strcpy(row->domain, name);
            ++row->count;
            return;
        }
    }
}

static void count_client(uint32_t address, bool blocked)
{
    for (unsigned i = 0; i < CLIENTS; ++i) {
        client_t *row = &state->clients[i];
        if (!row->count || row->ip == address) {
            row->ip = address;
            ++row->count;
            row->blocked += blocked;
            return;
        }
    }
    ++state->untracked;
}

// Caller holds data_lock and checked the network generation.
static void record(const dns_request_t *req, uint32_t from, outcome_t result, int latency)
{
    const uint32_t seconds = (uint32_t)(now_ms() / 1000u);
    const unsigned hour = seconds / 3600u;
    bucket_t *bucket = &state->hours[hour % HOURS];
    if (bucket->hour != hour) *bucket = (bucket_t){.hour = hour};
    ++bucket->total;
    ++state->total;
    if (result == BLOCKED) {
        ++state->blocked;
        ++bucket->blocked;
    }
    if (result == ALLOWED || result == CACHED) ++bucket->allowed;
    state->hits += result == CACHED;
    state->errors += result == UPSTREAM_ERROR || result == TRUNCATED;
    state->truncated += result == TRUNCATED;
    if (!state->logging) return;
    count_client(from, result == BLOCKED);
    if (result == BLOCKED && req->question.name[0]) count_domain(req->question.name);
    log_t *entry = &state->logs[state->log_head];
    *entry = (log_t){.ip = from, .uptime_s = seconds, .latency = latency, .type = req->question.type, .result = result};
    strcpy(entry->domain, req->question.name);
    state->log_head = (state->log_head + 1) % LOGS;
    if (state->log_count < LOGS) ++state->log_count;
}

static worker_data_t *forwarder_for(uint32_t source, const dns_question_t *question)
{
    for (unsigned i = 0; i < WORKERS; ++i) {
        worker_data_t *worker = &worker_buffers[i];
        if (worker->forwarding_generation == generation &&
            dns_route_reentered(worker->attempted, worker->attempted_count, worker->forwarding_question,
                                source, question)) return worker;
    }
    return NULL;
}

static void worker(void *context)
{
    worker_data_t *data = context;
    job_t *job = &data->job;
    uint8_t *answer = data->answer;
    for (;;) {
        xQueueReceive(jobs, job, portMAX_DELAY);
        perf_trace_t trace = {0};
        elapsed_since(&trace, PERF_QUEUE, job->received_us);
        uint64_t start = now_ms();
        bool tcp = job->connection >= 0;
        if (tcp) {
            const uint64_t read_start = now_us();
            job->length = dns_stream_read(job->connection, job->query, DNS_QUERY_CAP, start + TCP_IN_MS, now_ms);
            elapsed_since(&trace, PERF_TCP_READ, read_start);
        }
        dns_request_t req;
        if (!dns_request_parse(job->query, job->length, &req)) {
            lock();
            if (job->generation == generation) ++state->malformed;
            unlock();
            if (tcp) close(job->connection);
            continue;
        }
        timed_lock(&trace);
        if (job->generation != generation) {
            unlock();
            if (tcp) close(job->connection);
            continue;
        }
        const wifi_dns_network_t route = network;
        const uint32_t sample_sequence = state->upstream_sample_sequence;
        const uint64_t lookup_time = now_ms();
        const bool filtering = filtering_locked(lookup_time);
        const unsigned revision = filter_epoch.revision;
        unlock();

        int elapsed = -1;
        size_t length = 0;
        outcome_t outcome = ALLOWED;
        if (!job->health_probe && filtering && req.question.class_code == 1 && timed_policy(&trace, req.question.name)) {
            outcome = BLOCKED;
            length = dns_build_reply(job->query, &req, answer, 3, false);
        } else if (!job->health_probe) {
            timed_lock(&trace);
            if (job->generation == generation && revision == filter_epoch.revision) {
                const uint64_t cache_start = now_us();
                length = dns_cache_get(&cache, &req, job->query, answer, now_ms());
                elapsed_since(&trace, PERF_CACHE, cache_start);
            }
            unlock();
            if (length) outcome = CACHED;
        }

        if (!length) {
            dns_endpoint_t servers[DNS_ROUTE_CAP];
            bool loop;
            const unsigned count = dns_route_select(route.upstream, route.address, job->peer.sin_addr.s_addr,
                                                    servers, &loop);
            timed_lock(&trace);
            const bool current = job->generation == generation;
            worker_data_t *reflected = current ? forwarder_for(job->peer.sin_addr.s_addr, &req.question) : NULL;
            const bool reentered = reflected != NULL;
            if (reflected) reflected->reflected = true;
            data->reflected = false;
            if (current && count && !reentered) {
                data->forwarding_question = &req.question;
                data->forwarding_generation = job->generation;
                data->attempted_count = count;
                for (unsigned i = 0; i < count; ++i) data->attempted[i] = servers[i].address;
            }
            unlock();
            const uint64_t before = now_ms();
            dns_exchange_t reply = {0};
            if (current && count && !reentered) {
                const uint64_t upstream_start = now_us();
                reply = dns_exchange(servers, count, route.address, job->query, job->length,
                                     &req, (uint16_t)esp_random(), answer, ATTEMPT_MS, now_ms);
                elapsed_since(&trace, PERF_UPSTREAM, upstream_start);
            }
            timed_lock(&trace);
            data->forwarding_question = NULL;
            data->attempted_count = 0;
            if (job->generation == generation &&
                (!job->health_probe || sample_sequence == state->upstream_sample_sequence)) {
                ++state->upstream_sample_sequence;
                state->sampled_by_probe = job->health_probe;
                state->forwarding_loops += loop || reentered;
                state->upstream = reply.size ? (reply.endpoint || loop || data->reflected ? 3 : 1) :
                    loop || reentered || data->reflected ? 4 : count ? 2 : 0;
                state->upstream_ip = reply.size ? servers[reply.endpoint].address : 0;
                state->latency = reply.size ? (int)(now_ms() - before) : -1;
                elapsed = state->latency;
            }
            unlock();
            // Internal probes share forwarding and loop detection. They have no client socket.
            if (job->health_probe) continue;
            if (reply.size) {
                length = reply.size;
            } else {
                outcome = reply.truncated ? TRUNCATED : UPSTREAM_ERROR;
                length = dns_build_reply(job->query, &req, answer, reply.truncated ? 0 : 2, reply.truncated);
            }
        }

        timed_lock(&trace);
        const bool send = job->generation == generation;
        bool written = false;
        uint64_t send_end = 0;
        if (send) {
            const uint64_t now = now_ms();
            const bool blocked = filtering_locked(now) && req.question.class_code == 1 &&
                                 timed_policy(&trace, req.question.name);
            switch (dns_filter_reply(outcome == BLOCKED, blocked)) {
            case DNS_FILTER_BLOCK:
                outcome = BLOCKED;
                length = dns_build_reply(job->query, &req, answer, 3, false);
                break;
            case DNS_FILTER_RETRY:
                outcome = POLICY_CHANGED;
                length = dns_build_reply(job->query, &req, answer, 2, false);
                break;
            case DNS_FILTER_KEEP:
                if (outcome == ALLOWED && revision == filter_epoch.revision) {
                    const uint64_t cache_start = now_us();
                    dns_cache_put(&cache, &req, answer, length, now);
                    elapsed_since(&trace, PERF_CACHE, cache_start);
                }
                break;
            }
            if (!tcp && length > req.udp_limit) length = dns_build_reply(job->query, &req, answer, 0, true);
            record(&req, job->peer.sin_addr.s_addr, outcome, elapsed);
            if (!tcp && udp_listener >= 0) {
                const uint64_t tx_start = now_us();
                written = sendto(udp_listener, answer, length, 0, (struct sockaddr *)&job->peer,
                                 sizeof(job->peer)) == (ssize_t)length;
                send_end = now_us();
                trace.elapsed[PERF_WRITE] = send_end - tx_start;
            }
        }
        unlock();
        if (tcp) {
            if (send) {
                const uint64_t tx_start = now_us();
                written = dns_stream_write(job->connection, answer, length, now_ms() + TCP_IN_MS, now_ms);
                send_end = now_us();
                trace.elapsed[PERF_WRITE] = send_end - tx_start;
            }
        }
        if (send) {
            if (send_end) {
                trace.elapsed[PERF_TOTAL] = send_end - job->received_us;
                trace.stages |= (1u << PERF_TOTAL) | (1u << PERF_WRITE);
            }
            record_performance(tcp, outcome, &trace, written);
        }
        if (tcp) {
            close(job->connection);
        }
    }
}

static bool private_ipv4(uint32_t ip)
{
    const uint32_t host = ntohl(ip);
    return (host >> 24) == 10 || (host >> 20) == 0xac1 || (host >> 16) == 0xc0a8 ||
           (host >> 16) == 0xa9fe;
}

static bool local_peer(const wifi_dns_network_t *subnet, const struct sockaddr_in *peer)
{
    const uint32_t ip = peer->sin_addr.s_addr;
    return peer->sin_family == AF_INET && peer->sin_port && private_ipv4(ip) &&
           ((subnet->address ^ ip) & subnet->mask) == 0 &&
           (ip & ~subnet->mask) != 0 && (ip & ~subnet->mask) != ~subnet->mask;
}

static int open_listener(uint32_t ip, int type)
{
    const int fd = socket(AF_INET, type, 0);
    if (fd < 0) return -1;
    const struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(DNS_PORT), .sin_addr.s_addr = ip};
    if (type == SOCK_STREAM) {
        const int reuse = 1;
        (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    }
    if (fd < FD_SETSIZE && dns_socket_nonblocking(fd) &&
        bind(fd, (const struct sockaddr *)&address, sizeof(address)) == 0 &&
        (type != SOCK_STREAM || listen(fd, QUEUE_SIZE) == 0)) return fd;
    close(fd);
    return -1;
}

static void dispatch(const wifi_dns_network_t *subnet, job_t *job)
{
    if (local_peer(subnet, &job->peer)) {
        if (job->connection < 0) {
            // Detect replies-as-queries from an upstream before placing them on the worker queue.
            bool possible_loop = false;
            for (unsigned i = 0; i < DNS_ROUTE_CAP; ++i) {
                possible_loop |= subnet->upstream[i] == job->peer.sin_addr.s_addr;
            }
            dns_request_t req;
            if (possible_loop && dns_request_parse(job->query, job->length, &req)) {
                lock();
                worker_data_t *reflected = forwarder_for(job->peer.sin_addr.s_addr, &req.question);
                if (reflected) {
                    reflected->reflected = true;
                    uint8_t response[12 + DNS_NAME_CAP + 1 + 4 + 11];
                    const size_t length = dns_build_reply(job->query, &req, response, 2, false);
                    if (udp_listener >= 0) {
                        (void)sendto(udp_listener, response, length, 0,
                                     (struct sockaddr *)&job->peer, sizeof(job->peer));
                    }
                    ++state->forwarding_loops;
                    state->upstream = 4;
                    record(&req, job->peer.sin_addr.s_addr, UPSTREAM_ERROR, -1);
                    unlock();
                    return;
                }
                unlock();
            }
        }
        if (xQueueSend(jobs, job, 0) == pdTRUE) return;
    }
    if (job->connection >= 0) close(job->connection);
    lock();
    ++state->dropped;
    unlock();
}

static void listener(void *unused)
{
    int tcp = -1, udp = -1;
    wifi_dns_network_t current = {0};
    uint64_t retry_at = 0, health_due = 0;
    for (;;) {
        wifi_dns_network_t candidate = {0};
        if (!wifi_dns_network(&candidate) || !private_ipv4(candidate.address) ||
            !candidate.mask || ntohl(candidate.mask) > UINT32_C(0xfffffffc)) {
            candidate = (wifi_dns_network_t){0};
        }
        lock();
        if (candidate.address && manual_upstreams[0]) {
            memcpy(candidate.upstream, manual_upstreams, sizeof(candidate.upstream));
        }
        const bool rebind = candidate.address != current.address || candidate.mask != current.mask ||
                            (candidate.address && (udp < 0 || tcp < 0) && now_ms() >= retry_at);
        if (rebind || dns_route_requires_sync(candidate.upstream, current.upstream, network.upstream)) {
            ++generation;
            health_due = 0;
            if (rebind) {
                udp_listener = -1;
                state->listening = false;
            }
            state->latency = -1;
            state->upstream = 0;
            state->upstream_ip = 0;
            dns_cache_clear(&cache);
            network = current = candidate;
        }
        unlock();
        if (rebind) {
            if (tcp >= 0) close(tcp);
            if (udp >= 0) close(udp);
            tcp = udp = -1;
            if (current.address) {
                udp = open_listener(current.address, SOCK_DGRAM);
                tcp = open_listener(current.address, SOCK_STREAM);
                if (tcp < 0 || udp < 0) {
                    if (tcp >= 0) close(tcp);
                    if (udp >= 0) close(udp);
                    tcp = udp = -1;
                }
                retry_at = now_ms() + 1000;
                lock();
                udp_listener = udp;
                state->listening = tcp >= 0 && udp >= 0;
                unlock();
            }
        }

        if (tcp < 0 || udp < 0) {
            vTaskDelay(pdMS_TO_TICKS(250));
            continue;
        }
        job_t job = {.connection = -1};
        lock();
        job.generation = generation;
        const bool check = dns_health_due(state->upstream==1, network.upstream, now_ms(), health_due);
        unlock();
        if (check) {
            job.health_probe = true;
            job.length = dns_health_question(job.query);
            job.received_us = now_us();
            health_due = now_ms() + (xQueueSend(jobs, &job, 0) == pdTRUE ? 30000 : 1000);
            job.health_probe = false;
        }
        fd_set sockets;
        FD_ZERO(&sockets);
        FD_SET(tcp, &sockets);
        FD_SET(udp, &sockets);
        struct timeval wait = {.tv_usec = 250000};
        if (select((tcp > udp ? tcp : udp) + 1, &sockets, NULL, NULL, &wait) <= 0) continue;
        lock();
        job.generation = generation;
        unlock();
        if (FD_ISSET(udp, &sockets)) {
            socklen_t size = sizeof(job.peer);
            const int length = recvfrom(udp, job.query, sizeof(job.query), 0, (struct sockaddr *)&job.peer, &size);
            if (length > 0) {
                job.received_us = now_us();
                job.length = (uint16_t)length;
                dispatch(&current, &job);
            }
        }
        if (FD_ISSET(tcp, &sockets)) {
            socklen_t size = sizeof(job.peer);
            job.connection = accept(tcp, (struct sockaddr *)&job.peer, &size);
            job.length = 0;
            if (job.connection >= 0) {
                job.received_us = now_us();
                if (dns_socket_nonblocking(job.connection)) dispatch(&current, &job);
                else close(job.connection);
            }
        }
    }
}

esp_err_t dns_service_start(bool enabled, bool logging)
{
    bool psram = heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0;
    const uint32_t caps = MALLOC_CAP_8BIT | (psram ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL);
    cache.capacity = psram ? 96 : 20;
    cache.entries = heap_caps_calloc(cache.capacity, sizeof(dns_cache_entry_t), caps);
    state = heap_caps_calloc(1, sizeof(metrics_t), caps);
    worker_data_t *buffers = heap_caps_calloc(WORKERS, sizeof(worker_data_t), caps);
    data_lock = xSemaphoreCreateMutex();
    jobs = xQueueCreate(QUEUE_SIZE, sizeof(job_t));
    if (!data_lock || !jobs || !state || !cache.entries || !buffers || !dns_policy_init(psram)) {
        free(cache.entries);
        free(state);
        free(buffers);
        if (jobs) vQueueDelete(jobs);
        if (data_lock) vSemaphoreDelete(data_lock);
        return ESP_ERR_NO_MEM;
    }
    worker_buffers = buffers;
    dns_policy_load_upstreams(manual_upstreams);
    if (!dns_upstream_eligible(manual_upstreams[0]) ||
        (manual_upstreams[1] && !dns_upstream_eligible(manual_upstreams[1]))) {
        memset(manual_upstreams, 0, sizeof(manual_upstreams));
    }
    state->latency = -1;
    state->enabled = enabled;
    state->logging = logging;
    unsigned created = 0;
    for (; created < WORKERS; ++created) {
        if (xTaskCreate(worker, "dns_worker", 5600, &buffers[created], 4, &worker_tasks[created]) != pdPASS) break;
    }
    if (created != WORKERS || xTaskCreate(listener, "dns_listener", 4000, NULL, 4, &listener_task) != pdPASS) {
        for (unsigned i = 0; i < created; ++i) vTaskDelete(worker_tasks[i]);
        free(cache.entries);
        free(state);
        free(buffers);
        vQueueDelete(jobs);
        vSemaphoreDelete(data_lock);
        return ESP_ERR_NO_MEM;
    }
    available = true;
    return ESP_OK;
}

static void ip_json(cJSON *root, const char *field, uint32_t ip)
{
    if (!ip) {
        cJSON_AddNullToObject(root, field);
        return;
    }
    char text[16];
    const struct in_addr address = {.s_addr = ip};
    if (inet_ntop(AF_INET, &address, text, sizeof(text))) cJSON_AddStringToObject(root, field, text);
    else cJSON_AddNullToObject(root, field);
}

bool dns_service_upstream_is_local(uint32_t address)
{
    lock();
    const bool is_local = address && address == network.address;
    unlock();
    return is_local;
}

esp_err_t dns_service_set_upstreams(const uint32_t addresses[DNS_ROUTE_CAP])
{
    const esp_err_t error = dns_policy_save_upstreams(addresses);
    if (error == ESP_OK) {
        lock();
        memcpy(manual_upstreams, addresses, sizeof(manual_upstreams));
        memcpy(network.upstream, addresses, sizeof(network.upstream));
        ++generation;
        state->upstream = 0;
        state->upstream_ip = 0;
        state->latency = -1;
        dns_cache_clear(&cache);
        unlock();
    }
    return error;
}

cJSON *dns_service_upstreams(void)
{
    cJSON *root = cJSON_CreateObject();
    lock();
    uint32_t manual[DNS_ROUTE_CAP], effective[DNS_ROUTE_CAP];
    memcpy(manual, manual_upstreams, sizeof(manual));
    memcpy(effective, network.upstream, sizeof(effective));
    unlock();
    cJSON_AddStringToObject(root, "source", manual[0] ? "manual" : "dhcp");
    ip_json(root, "primary", manual[0]);
    ip_json(root, "secondary", manual[1]);
    ip_json(root, "effective_primary", effective[0]);
    ip_json(root, "effective_secondary", effective[1]);
    return root;
}

static int compare_domains(const void *left, const void *right)
{
    const domain_count_t *a = left, *b = right;
    if (a->count == b->count) return strcmp(a->domain, b->domain);
    return a->count > b->count ? -1 : 1;
}

cJSON *dns_service_performance(void)
{
    cJSON *root = cJSON_CreateObject();
    if (!root) return NULL;
    cJSON_AddStringToObject(root, "units", "us");
    cJSON_AddBoolToObject(root, "percentile_upper_bounds", true);
    cJSON_AddNumberToObject(root, "dns_worker_priority", uxTaskPriorityGet(worker_tasks[0]));
    cJSON_AddNumberToObject(root, "dns_listener_priority", uxTaskPriorityGet(listener_task));
    static const char *const groups[] = {"cached", "blocked", "other"};
    for (unsigned transport = 0; transport < 2; ++transport) {
        cJSON *rows = cJSON_AddObjectToObject(root, transport ? "tcp" : "udp");
        for (unsigned group = 0; group < PERF_GROUPS; ++group) {
            perf_group_t copy;
            portENTER_CRITICAL(&performance_lock);
            copy = performance[transport][group];
            portEXIT_CRITICAL(&performance_lock);
            cJSON *row = cJSON_AddObjectToObject(rows, groups[group]);
            cJSON_AddNumberToObject(row, "write_failures", copy.write_failures);
            for (unsigned stage = 0; stage < PERF_STAGES; ++stage) {
                const dns_perf_histogram_t *histogram = &copy.stages[stage];
                if (!histogram->count) continue;
                cJSON *item = cJSON_AddObjectToObject(row, stage_names[stage]);
                cJSON_AddNumberToObject(item, "samples", histogram->count);
                cJSON_AddNumberToObject(item, "p50", dns_perf_percentile(histogram, 50));
                cJSON_AddNumberToObject(item, "p95", dns_perf_percentile(histogram, 95));
                cJSON_AddNumberToObject(item, "p99", dns_perf_percentile(histogram, 99));
                cJSON_AddNumberToObject(item, "max", histogram->max_us);
            }
        }
    }
    return root;
}

cJSON *dns_service_stats(void)
{
    // Snapshot under the resolver lock, then allocate JSON without blocking DNS workers.
    metrics_t *snapshot = malloc(sizeof(*snapshot));
    if (!snapshot) return NULL;
    lock();
    *snapshot = *state;
    const uint64_t now = now_ms();
    filtering_locked(now);
    const size_t cached = dns_cache_count(&cache, now);
    unlock();

    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "total", snapshot->total);
    cJSON_AddNumberToObject(root, "blocked", snapshot->blocked);
    cJSON_AddNumberToObject(root, "cache_hits", snapshot->hits);
    cJSON_AddNumberToObject(root, "upstream_errors", snapshot->errors);
    cJSON_AddNumberToObject(root, "forwarding_loops", snapshot->forwarding_loops);
    cJSON_AddNumberToObject(root, "malformed", snapshot->malformed);
    cJSON_AddNumberToObject(root, "dropped", snapshot->dropped);
    cJSON_AddNumberToObject(root, "tcp_fallback_errors", snapshot->truncated);
    cJSON_AddNumberToObject(root, "untracked_clients", snapshot->untracked);
    cJSON_AddNumberToObject(root, "cache_entries", cached);
    cJSON_AddNumberToObject(root, "cache_capacity", cache.capacity);
    cJSON_AddNumberToObject(root, "cache_bytes", cache.capacity * sizeof(dns_cache_entry_t));
    cJSON_AddBoolToObject(root, "listening", snapshot->listening);
    cJSON_AddBoolToObject(root, "enabled", snapshot->enabled);
    const uint64_t pause = snapshot->pause_until > now ? snapshot->pause_until - now : 0;
    cJSON_AddNumberToObject(root, "paused_s", (double)((pause + 999) / 1000));
    if (snapshot->latency >= 0) cJSON_AddNumberToObject(root, "latency_ms", snapshot->latency);
    else cJSON_AddNullToObject(root, "latency_ms");
    const char *const upstream_states[] = {"unknown", "online", "offline", "degraded", "loop"};
    cJSON_AddStringToObject(root, "upstream", upstream_states[snapshot->upstream]);
    cJSON_AddBoolToObject(root, "cache_only", cached && snapshot->listening &&
                         (snapshot->upstream == 2 || snapshot->upstream == 4));
    cJSON_AddStringToObject(root,"upstream_sample",snapshot->upstream == 0 ? "pending" :
                            snapshot->sampled_by_probe ? "probe" : "client");
    ip_json(root, "upstream_ip", snapshot->upstream_ip);
    cJSON *total = cJSON_AddArrayToObject(root, "history");
    cJSON *allowed = cJSON_AddArrayToObject(root, "history_allowed");
    cJSON *blocked = cJSON_AddArrayToObject(root, "history_blocked");
    const int current_hour = (int)(now / 3600000u);
    for (int offset = HOURS - 1; offset >= 0; --offset) {
        const int hour = current_hour - offset;
        bucket_t bucket = {0};
        if (hour >= 0 && snapshot->hours[hour % HOURS].hour == (unsigned)hour) bucket = snapshot->hours[hour % HOURS];
        cJSON_AddItemToArray(total, cJSON_CreateNumber(bucket.total));
        cJSON_AddItemToArray(allowed, cJSON_CreateNumber(bucket.allowed));
        cJSON_AddItemToArray(blocked, cJSON_CreateNumber(bucket.blocked));
    }
    cJSON *top = cJSON_AddArrayToObject(root, "top_blocked");
    qsort(snapshot->top, TOP, sizeof(snapshot->top[0]), compare_domains);
    for (unsigned i = 0; i < 5 && snapshot->top[i].count; ++i) {
        cJSON *row = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(top, row)) { cJSON_Delete(row); break; }
        cJSON_AddStringToObject(row, "domain", snapshot->top[i].domain);
        cJSON_AddNumberToObject(row, "count", snapshot->top[i].count);
    }
    cJSON *clients = cJSON_AddArrayToObject(root, "clients");
    for (unsigned i = 0; i < CLIENTS && snapshot->clients[i].count; ++i) {
        cJSON *row = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(clients, row)) { cJSON_Delete(row); break; }
        ip_json(row, "ip", snapshot->clients[i].ip);
        cJSON_AddNumberToObject(row, "total", snapshot->clients[i].count);
        cJSON_AddNumberToObject(row, "blocked", snapshot->clients[i].blocked);
    }
    free(snapshot);
    return root;
}

static const char *type_name(uint16_t type, char fallback[12])
{
    switch (type) {
    case 1: return "A";
    case 5: return "CNAME";
    case 12: return "PTR";
    case 15: return "MX";
    case 16: return "TXT";
    case 28: return "AAAA";
    case 33: return "SRV";
    case 64: return "SVCB";
    case 65: return "HTTPS";
    default: snprintf(fallback, 12, "TYPE%u", type); return fallback;
    }
}

cJSON *dns_service_queries(void)
{
    log_t *logs = malloc(sizeof(log_t) * LOGS);
    if (!logs) return NULL;
    lock();
    const size_t count = state->log_count;
    for (size_t i = 0; i < count; ++i) logs[i] = state->logs[(state->log_head + LOGS - 1 - i) % LOGS];
    unlock();
    cJSON *root = cJSON_CreateObject();
    cJSON *array = cJSON_AddArrayToObject(root, "items");
    for (size_t i = 0; i < count; ++i) {
        cJSON *row = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(array, row)) { cJSON_Delete(row); break; }
        char fallback[12];
        cJSON_AddStringToObject(row, "type", type_name(logs[i].type, fallback));
        cJSON_AddStringToObject(row, "domain", logs[i].domain[0] ? logs[i].domain : ".");
        cJSON_AddNumberToObject(row, "uptime_s", logs[i].uptime_s);
        cJSON_AddStringToObject(row, "result", outcome_names[logs[i].result]);
        if (logs[i].latency >= 0) cJSON_AddNumberToObject(row, "latency_ms", logs[i].latency);
        else cJSON_AddNullToObject(row, "latency_ms");
        ip_json(row, "client_ip", logs[i].ip);
    }
    free(logs);
    return root;
}


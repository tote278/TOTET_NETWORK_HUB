#include "web_server.h"
#include "vision.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdatomic.h>
#include "config_manager.h"
#include "dns_service.h"
#include "display_master.h"
#include "rgb_light.h"
#include "iot_link.h"
#include "dns_route.h"
#include "lwip/sockets.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "hub_security.h"
#include "mbedtls/platform_util.h"
#include "system_manager.h"
#include "web_assets.h"
#include "http_authority.h"
#include "wifi_manager.h"

#define API "/api/v1/"
#define MAX_BODY 2048

typedef struct {
    httpd_req_t *request;
    hub_config_t credentials;
    char password[65];
    int64_t started;
    uint32_t hashing_us, check_us;
    bool setup, valid, bridge;
} auth_job_t;

static QueueHandle_t auth_jobs;
static atomic_bool auth_busy;

typedef struct {
    size_t internal_before, internal_min, internal_after;
    size_t psram_before, psram_min, psram_after;
    uint32_t elapsed_us;
    size_t bytes;
    bool captured;
} import_measurement_t;

static import_measurement_t compact_measurement;

static void security_headers(httpd_req_t *req)
{
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(req, "Content-Security-Policy",
            "default-src 'self'; object-src 'none'; frame-ancestors 'none'; base-uri 'none'; "
            "img-src 'self' data:; style-src 'self'; connect-src 'self'");
}

static esp_err_t error(httpd_req_t *req, const char *status, const char *code)
{
    char body[96];
    snprintf(body, sizeof(body), "{\"error\":\"%s\"}", code);
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    esp_err_t sent = httpd_resp_sendstr(req, body);
    // Close failed POSTs so an unread request body cannot be reused.
    return req->method == HTTP_POST ? ESP_FAIL : sent;
}

static esp_err_t json(httpd_req_t *req, cJSON *value)
{
    char *data = cJSON_PrintUnformatted(value);
    cJSON_Delete(value);
    if (!data) {
        return error(req, "500 Internal Server Error", "out_of_memory");
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t sent = httpd_resp_sendstr(req, data);
    cJSON_free(data);
    return sent;
}

static esp_err_t ok(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static bool valid_host(httpd_req_t *req, char host[80])
{
    if (httpd_req_get_hdr_value_str(req, "Host", host, 80) != ESP_OK) {
        return false;
    }
    http_strip_default_port(host);
    return wifi_host_allowed(host);
}

static bool valid_origin(httpd_req_t *req, const char *host)
{
    char origin[92];
    if (httpd_req_get_hdr_value_len(req, "Origin")) {
        if (httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof(origin)) != ESP_OK ||
            strncmp(origin, "http://", 7) != 0) {
            return false;
        }
        http_strip_default_port(origin + 7);
        if (strcmp(origin + 7, host) != 0) {
            return false;
        }
    }
    char site[20];
    return httpd_req_get_hdr_value_str(req, "Sec-Fetch-Site", site, sizeof(site)) != ESP_OK ||
           strcmp(site, "cross-site") != 0;
}

static bool authenticated(httpd_req_t *req)
{
    char token[HUB_TOKEN_LEN + 1];
    size_t len = sizeof(token);
    return httpd_req_get_cookie_val(req, "totet_sid", token, &len) == ESP_OK &&
           security_session_matches(token);
}

static esp_err_t auth_info(httpd_req_t *req, bool authenticated)
{
    hub_config_t config;
    config_read(&config);
    cJSON *value = cJSON_CreateObject();
    cJSON_AddBoolToObject(value, "authenticated", authenticated);
    cJSON_AddBoolToObject(value, "setup_required", !config.admin_set);
    mbedtls_platform_zeroize(&config, sizeof(config));
    cJSON_AddStringToObject(value, "mode", "firmware");
    if (authenticated) {
        cJSON_AddStringToObject(value, "csrf", security_csrf());
    } else {
        cJSON_AddNullToObject(value, "csrf");
    }
    return json(req, value);
}

static const char *string_field(const cJSON *object, const char *key)
{
    return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, key));
}

static void auth_release(auth_job_t *job)
{
    if (job->request) (void)httpd_req_async_handler_complete(job->request);
    mbedtls_platform_zeroize(job, sizeof(*job));
    free(job);
    atomic_store(&auth_busy, false);
}

static esp_err_t auth_reply(auth_job_t *job, hub_config_t *current)
{
    httpd_req_t *req = job->request;
    if (job->setup == (bool)current->admin_set ||
        (!job->setup && (memcmp(current->digest, job->credentials.digest, sizeof(current->digest)) ||
                         memcmp(current->salt, job->credentials.salt, sizeof(current->salt))))) {
        return error(req, "409 Conflict", "authentication_changed");
    }
    if (job->setup) {
        memcpy(current->digest, job->credentials.digest, sizeof(current->digest));
        memcpy(current->salt, job->credentials.salt, sizeof(current->salt));
        current->admin_set = job->valid;
        if (!job->valid || config_save(current) != ESP_OK) return error(req, "500 Internal Server Error", "storage_error");
        system_record("admin_configured");
    } else if (!job->valid) {
        security_login_failed();
        return error(req, "401 Unauthorized", "invalid_password");
    }
    if (job->bridge) {
        security_bridge_open();
        cJSON *response = cJSON_CreateObject();
        cJSON_AddStringToObject(response, "token", security_bridge_token());
        return json(req, response);
    }
    const int64_t started = esp_timer_get_time();
    security_open();
    const int64_t created = esp_timer_get_time();
    char cookie[166], timing[145];
    snprintf(cookie, sizeof(cookie), "totet_sid=%s; Path=/api/v1; HttpOnly; SameSite=Strict; Max-Age=%d",
             security_session(), HUB_SESSION_SECONDS);
    snprintf(timing, sizeof(timing), "pbkdf2;dur=%.3f, auth_check;dur=%.3f, session;dur=%.3f, application;dur=%.3f",
             job->hashing_us / 1000.0, job->check_us / 1000.0, (created - started) / 1000.0,
             (created - job->started) / 1000.0);
    httpd_resp_set_hdr(req, "Server-Timing", timing);
    httpd_resp_set_hdr(req, "Set-Cookie", cookie);
    return auth_info(req, true);
}

static void finish_auth(void *arg)
{
    auth_job_t *job = arg;
    hub_config_t current;
    config_read(&current);
    if (auth_reply(job, &current) != ESP_OK) {
        (void)httpd_sess_trigger_close(job->request->handle, httpd_req_to_sockfd(job->request));
    }
    mbedtls_platform_zeroize(&current, sizeof(current));
    auth_release(job);
}

static void auth_worker(void *arg)
{
    for (;;) {
        auth_job_t *job = NULL;
        xQueueReceive(auth_jobs, &job, portMAX_DELAY);
        const int64_t started = esp_timer_get_time();
        job->valid = job->setup ? security_set_password(&job->credentials, job->password) :
                                  security_check_password(&job->credentials, job->password);
        job->check_us = (uint32_t)(esp_timer_get_time() - started);
        job->hashing_us = security_hash_measurement_us();
        mbedtls_platform_zeroize(job->password, sizeof(job->password));
        // Session mutation and response stay serialized with the other HTTP handlers.
        bool queued = false;
        for (int i = 0; i < 10 && !queued; ++i) {
            queued = httpd_queue_work(job->request->handle, finish_auth, job) == ESP_OK;
            if (!queued) vTaskDelay(pdMS_TO_TICKS(100));
        }
        if (!queued) auth_release(job);
    }
}

static esp_err_t authenticate(httpd_req_t *req, const cJSON *body, bool setup, bool bridge)
{
    if (!security_login_allowed()) return error(req, "429 Too Many Requests", "rate_limited");
    const char *password = string_field(body, "password");
    if (!security_valid_password(password)) {
        if (!setup) security_login_failed();
        return setup ? error(req, "400 Bad Request", "invalid_input") : error(req, "401 Unauthorized", "invalid_password");
    }
    if (atomic_exchange(&auth_busy, true)) return error(req, "503 Service Unavailable", "authentication_busy");
    auth_job_t *job = calloc(1, sizeof(*job));
    if (!job) {
        atomic_store(&auth_busy, false);
        return error(req, "503 Service Unavailable", "out_of_memory");
    }
    config_read(&job->credentials);
    if (setup == (bool)job->credentials.admin_set) {
        auth_release(job);
        return error(req, "409 Conflict", setup ? "already_configured" : "setup_required");
    }
    job->started = esp_timer_get_time();
    job->setup = setup;
    job->bridge = bridge;
    strcpy(job->password, password);
    if (httpd_req_async_handler_begin(req, &job->request) != ESP_OK) {
        auth_release(job);
        return error(req, "503 Service Unavailable", "authentication_unavailable");
    }
    if (xQueueSend(auth_jobs, &job, 0) != pdTRUE) {
        (void)error(job->request, "503 Service Unavailable", "authentication_busy");
        auth_release(job);
    }
    return ESP_OK;
}

static cJSON *public_config(void)
{
    hub_config_t config;
    config_read(&config);
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "hostname", config.hostname);
    cJSON_AddStringToObject(root, "wifi_ssid", config.wifi_ssid);
    cJSON_AddBoolToObject(root, "dns_enabled", config.dns_enabled);
    cJSON_AddBoolToObject(root, "dns_logging", config.dns_logging);
    mbedtls_platform_zeroize(&config, sizeof(config));
    return root;
}

static bool apply_config(hub_config_t *candidate, const cJSON *body)
{
    const cJSON *field;
    cJSON_ArrayForEach(field, body) {
        if (strcmp(field->string, "hostname") != 0 && strcmp(field->string, "wifi_ssid") != 0 &&
            strcmp(field->string, "wifi_password") != 0 && strcmp(field->string, "dns_enabled") != 0 &&
            strcmp(field->string, "dns_logging") != 0) {
            return false;
        }
    }
    const cJSON *host = cJSON_GetObjectItemCaseSensitive(body, "hostname");
    const cJSON *ssid = cJSON_GetObjectItemCaseSensitive(body, "wifi_ssid");
    const cJSON *pwd = cJSON_GetObjectItemCaseSensitive(body, "wifi_password");
    const cJSON *enabled = cJSON_GetObjectItemCaseSensitive(body, "dns_enabled");
    const cJSON *logging = cJSON_GetObjectItemCaseSensitive(body, "dns_logging");
    if (host && (!cJSON_IsString(host) || !config_valid_hostname(host->valuestring))) {
        return false;
    }
    if (ssid && (!cJSON_IsString(ssid) || strlen(ssid->valuestring) > 32)) {
        return false;
    }
    if (pwd && (!ssid || !cJSON_IsString(pwd))) {
        return false;
    }
    const char *network = ssid ? ssid->valuestring : candidate->wifi_ssid;
    const bool changed_ssid = strcmp(network, candidate->wifi_ssid) != 0;
    if (changed_ssid && *network && !pwd) {
        return false; // Prevent an old password from leaking to a newly named network.
    }
    if (pwd) {
        size_t length = strlen(pwd->valuestring);
        if (length && (!*network || length < 8 || length > 63)) {
            return false;
        }
    }
    if ((enabled && !cJSON_IsBool(enabled)) || (logging && !cJSON_IsBool(logging))) {
        return false;
    }
    if (host) {
        memset(candidate->hostname, 0, sizeof(candidate->hostname));
        strcpy(candidate->hostname, host->valuestring);
    }
    if (ssid) {
        memset(candidate->wifi_ssid, 0, sizeof(candidate->wifi_ssid));
        strcpy(candidate->wifi_ssid, network);
    }
    if (pwd || changed_ssid) {
        memset(candidate->wifi_password, 0, sizeof(candidate->wifi_password));
        if (pwd) {
            strcpy(candidate->wifi_password, pwd->valuestring);
        }
    }
    if (enabled) candidate->dns_enabled = cJSON_IsTrue(enabled);
    if (logging) candidate->dns_logging = cJSON_IsTrue(logging);
    return true;
}

static esp_err_t save_config(httpd_req_t *req, const cJSON *body)
{
    if (config_read_wifi_trial(NULL)) return error(req, "409 Conflict", "wifi_trial_in_progress");
    hub_config_t current;
    config_read(&current);
    hub_config_t candidate = current;
    if (!apply_config(&candidate, body)) {
        mbedtls_platform_zeroize(&current, sizeof(current));
        mbedtls_platform_zeroize(&candidate, sizeof(candidate));
        return error(req, "400 Bad Request", "invalid_input");
    }
    const bool wifi_changed = strcmp(candidate.wifi_ssid, current.wifi_ssid) ||
                             strcmp(candidate.wifi_password, current.wifi_password);
    const bool trial = wifi_changed && candidate.wifi_ssid[0];
    const bool restart = wifi_changed || strcmp(candidate.hostname, current.hostname);
    const bool enabled = candidate.dns_enabled, logging = candidate.dns_logging;
    const bool changed = restart || enabled != current.dns_enabled || logging != current.dns_logging;
    const esp_err_t saved = trial ? config_stage_wifi(&candidate) : changed ? config_save(&candidate) : ESP_OK;
    mbedtls_platform_zeroize(&current, sizeof(current));
    mbedtls_platform_zeroize(&candidate, sizeof(candidate));
    if (saved != ESP_OK) {
        return error(req, "500 Internal Server Error", "storage_error");
    }
    if (changed) {
        system_record(trial ? "wifi_trial_staged" : "configuration_saved");
        if (!trial && dns_service_available()) dns_service_configure(enabled, logging);
    }
    cJSON *result = public_config();
    if (trial) cJSON_AddBoolToObject(result, "wifi_trial", true);
    esp_err_t sent = json(req, result);
    if (restart) system_schedule_restart();
    return sent;
}

static cJSON *system_status(void)
{
    hub_config_t config;
    config_read(&config);
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "mode", "firmware");
    cJSON_AddStringToObject(root, "hostname", config.hostname);
    mbedtls_platform_zeroize(&config, sizeof(config));
    system_add_metrics(root);
    cJSON *wifi = wifi_status();
    if (!cJSON_AddItemToObject(root, "wifi", wifi)) cJSON_Delete(wifi);
    cJSON *modules = cJSON_AddObjectToObject(root, "modules");
    const char *active[] = {"system", "wifi", "wifi_analyzer", "security", "storage"};
    cJSON_AddStringToObject(modules, "dns", dns_service_available() ? "active" : "not_implemented");
    cJSON_AddStringToObject(modules, "display", "active");
    const char *future[] = {"network_devices", "wol", "monitor", "iot", "robot", "ota"};
    for (size_t i = 0; i < sizeof(active) / sizeof(*active); ++i) {
        cJSON_AddStringToObject(modules, active[i], "active");
    }
    for (size_t i = 0; i < sizeof(future) / sizeof(*future); ++i) {
        cJSON_AddStringToObject(modules, future[i], "not_implemented");
    }
    return root;
}

static esp_err_t rule_response(httpd_req_t *req, hub_rule_result_t result)
{
    switch (result) {
    case HUB_RULES_OK:
        dns_service_clear_cache();
        return json(req, dns_service_rules());
    case HUB_RULES_INVALID: return error(req, "400 Bad Request", "invalid_input");
    case HUB_RULES_NOT_ACTIVE: return error(req, "409 Conflict", "compact_not_active");
    case HUB_RULES_LIMIT: return error(req, "409 Conflict", "rule_limit");
    default: return error(req, "500 Internal Server Error", "storage_error");
    }
}

static size_t read_body(httpd_req_t *req, char *output)
{
    const int64_t deadline = esp_timer_get_time() + 2000000;
    size_t read = 0;
    while (read < req->content_len && esp_timer_get_time() < deadline) {
        int amount = httpd_req_recv(req, output + read, req->content_len - read);
        if (amount <= 0) break;
        read += (size_t)amount;
    }
    return read;
}

static esp_err_t import_rules(httpd_req_t *req)
{
    if (!dns_service_available()) return error(req, "501 Not Implemented", "not_implemented");
    char type[64];
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strncasecmp(type, "text/plain", 10) || (type[10] && type[10] != ';')) {
        return error(req, "415 Unsupported Media Type", "text_required");
    }
    if (req->content_len > dns_service_import_limit()) return error(req, "413 Payload Too Large", "request_too_large");
    uint32_t caps = MALLOC_CAP_8BIT | (req->content_len > 8192 ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL);
    char *raw = heap_caps_malloc(req->content_len + 1, caps);
    if (!raw) return error(req, "500 Internal Server Error", "out_of_memory");
    size_t length = read_body(req, raw);
    hub_rule_result_t result = length == req->content_len ? dns_service_replace_rules(raw, length) : HUB_RULES_INVALID;
    free(raw);
    return rule_response(req, result);
}

static esp_err_t import_compact(httpd_req_t *req)
{
    if (!dns_service_available()) return error(req, "501 Not Implemented", "not_implemented");
    char type[48];
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strcasecmp(type, "application/octet-stream")) {
        return error(req, "415 Unsupported Media Type", "binary_required");
    }
    if (req->content_len < 16) return rule_response(req, HUB_RULES_INVALID);
    if (req->content_len > dns_service_compact_limit()) return error(req, "413 Payload Too Large", "request_too_large");
    const uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    const uint32_t psram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    const int64_t started = esp_timer_get_time();
    compact_measurement = (import_measurement_t){.bytes = req->content_len,
        .internal_before = heap_caps_get_free_size(internal), .psram_before = heap_caps_get_free_size(psram),
        .captured = heap_caps_monitor_local_minimum_free_size_start() == ESP_OK};
    uint8_t *body = dns_service_compact_buffer(req->content_len);
    const bool allocated = body != NULL;
    const size_t received = allocated ? read_body(req, (char *)body) : 0;
    const hub_rule_result_t result = received == req->content_len ? dns_service_replace_compact(body, received) : HUB_RULES_INVALID;
    if (result != HUB_RULES_OK) free(body);
    if (compact_measurement.captured) {
        compact_measurement.internal_min = heap_caps_get_minimum_free_size(internal);
        compact_measurement.psram_min = heap_caps_get_minimum_free_size(psram);
        (void)heap_caps_monitor_local_minimum_free_size_stop();
    }
    compact_measurement.internal_after = heap_caps_get_free_size(internal);
    compact_measurement.psram_after = heap_caps_get_free_size(psram);
    compact_measurement.elapsed_us = (uint32_t)(esp_timer_get_time() - started);
    if (!allocated) return error(req, "503 Service Unavailable", "memory_budget");
    return rule_response(req, result);
}

static cJSON *import_metrics(void)
{
    cJSON *root = cJSON_CreateObject();
    const import_measurement_t *m = &compact_measurement;
    cJSON_AddBoolToObject(root, "captured", m->captured);
    cJSON_AddNumberToObject(root, "bytes", m->bytes);
    cJSON_AddNumberToObject(root, "elapsed_us", m->elapsed_us);
    cJSON_AddNumberToObject(root, "internal_before_bytes", m->internal_before);
    cJSON_AddNumberToObject(root, "internal_after_bytes", m->internal_after);
    cJSON_AddNumberToObject(root, "psram_before_bytes", m->psram_before);
    cJSON_AddNumberToObject(root, "psram_after_bytes", m->psram_after);
    if (m->captured) {
        cJSON_AddNumberToObject(root, "internal_min_bytes", m->internal_min);
        cJSON_AddNumberToObject(root, "psram_min_bytes", m->psram_min);
    }
    return root;
}

static bool read_upstream(const cJSON *body, const char *name, uint32_t *out)
{
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(body, name);
    if (cJSON_IsNull(value) || !value) {
        *out = 0;
        return true;
    }
    struct in_addr parsed;
    if (!cJSON_IsString(value) || inet_pton(AF_INET, value->valuestring, &parsed) != 1 ||
        !dns_upstream_eligible(parsed.s_addr) || dns_service_upstream_is_local(parsed.s_addr)) return false;
    *out = parsed.s_addr;
    return true;
}

static bool known_unavailable(const char *route, bool post)
{
    const char *reads[] = {"dns/stats", "dns/queries", "dns/blocklist", "dns/upstreams", "network/devices",
                           "monitor/status", "iot/devices", "robot/status", "ota/status", "simulation/scenario"};
    const char *writes[] = {"dns/blocklist/update", "dns/whitelist", "dns/blacklist", "dns/cache/clear", "dns/pause", "dns/blocklist/rollback", "dns/upstreams",
                            "network/scan", "wol/send", "simulation/scenario", "simulation/reset", "simulation/query"};
    const char **routes = post ? writes : reads;
    const size_t count = post ? sizeof(writes)/sizeof(*writes) : sizeof(reads)/sizeof(*reads);
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(route, routes[i]) == 0) return true;
    }
    return false;
}

static esp_err_t handle_read(httpd_req_t *req, const char *route)
{
    if (!strcmp(route,"vision/status")) return json(req,vision_status(false));
    if (!strcmp(route,"vision/usb")) return json(req,vision_status(true));
    if (!strcmp(route,"vision/frame")) return vision_frame(req,false);
    if (!strcmp(route,"vision/result")) return vision_frame(req,true);
    if (strcmp(route, "display/status") == 0) return json(req, display_master_status());
    if (strcmp(route, "iot/peripherals") == 0) return json(req, display_master_iot());
    if (strcmp(route, "iot/rgb") == 0) return json(req, rgb_light_status());
    if (strcmp(route, "iot/automation") == 0) return json(req, automation_status());
    if (dns_service_available()) {
        if (strcmp(route, "dns/upstreams") == 0) return json(req, dns_service_upstreams());
        if (strcmp(route, "dns/stats") == 0) return json(req, dns_service_stats());
        if (strcmp(route, "dns/performance") == 0) return json(req, dns_service_performance());
        if (strcmp(route, "dns/queries") == 0) return json(req, dns_service_queries());
        if (strcmp(route, "dns/blocklist") == 0) return json(req, dns_service_rules());
        if (strcmp(route, "dns/import_metrics") == 0) return json(req, import_metrics());
    }
    if (strcmp(route, "system/status") == 0) return json(req, system_status());
    if (strcmp(route, "config") == 0) return json(req, public_config());
    if (strcmp(route, "logs") == 0) return json(req, system_logs());
    if (strcmp(route, "wifi/scan") == 0) return json(req, wifi_scan_results());
    if (strcmp(route, "system/resources") == 0) {
        cJSON *value = cJSON_CreateObject();
        const uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
        cJSON_AddNumberToObject(value, "internal_free_bytes", heap_caps_get_free_size(internal));
        cJSON_AddNumberToObject(value, "internal_min_bytes", heap_caps_get_minimum_free_size(internal));
        cJSON_AddNumberToObject(value, "largest_internal_block_bytes", heap_caps_get_largest_free_block(internal));
        if (dns_service_available()) {
            cJSON_AddNumberToObject(value, "dns_stack_min_bytes", dns_service_stack_min_bytes());
        } else {
            cJSON_AddNullToObject(value, "dns_stack_min_bytes");
        }
        return json(req, value);
    }
    if (strcmp(route, "system/health") == 0 || strcmp(route, "storage/status") == 0) {
        cJSON *value = cJSON_CreateObject();
        if (strcmp(route, "system/health") == 0) {
            cJSON_AddStringToObject(value, "state", "active");
            cJSON_AddStringToObject(value, "mode", "firmware");
        } else {
            cJSON_AddStringToObject(value, "config", "nvs");
            cJSON_AddBoolToObject(value, "persistent", true);
        }
        return json(req, value);
    }
    if (known_unavailable(route, false)) return error(req, "501 Not Implemented", "not_implemented");
    return error(req, "404 Not Found", "not_found");
}

static bool display_number(const cJSON *value, uint32_t limit, uint32_t *number)
{
    if (!cJSON_IsNumber(value) || !(value->valuedouble >= 0 && value->valuedouble <= limit) ||
        (uint32_t)value->valuedouble != value->valuedouble) return false;
    *number = (uint32_t)value->valuedouble;
    return true;
}

static bool display_bytes(const cJSON *value, uint8_t *out, size_t count)
{
    if (!cJSON_IsArray(value) || cJSON_GetArraySize(value) != count) return false;
    const cJSON *item;
    cJSON_ArrayForEach(item,value) {
        uint32_t number;
        if (!display_number(item,255,&number)) return false;
        *out++ = (uint8_t)number;
    }
    return true;
}

static size_t display_timeline(const cJSON *value,uint8_t *data)
{
    const int count=cJSON_GetArraySize(value);
    if (!cJSON_IsArray(value) || count<1 || count>DISPLAY_FRAME_CAP) return 0;
    data[5]=(uint8_t)count;
    for (int i=0;i<count;++i) {
        const cJSON *frame=cJSON_GetArrayItem(value,i);
        uint8_t *item=data+6+34*i;
        uint32_t duration;
        if (!display_number(cJSON_GetObjectItemCaseSensitive(frame,"duration_ms"),DISPLAY_MAX_DURATION,&duration) ||
            !display_bytes(cJSON_GetObjectItemCaseSensitive(frame,"columns"),item+2,32)) return 0;
        item[0]=duration>>8;
        item[1]=(uint8_t)duration;
    }
    return 6+34*count;
}

static esp_err_t display_command(httpd_req_t *req, const cJSON *body)
{
    const char *command = string_field(body, "command");
    if (!command) return error(req, "400 Bad Request", "invalid_input");
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(body, "value");
    uint8_t data[TOTET_UART_PAYLOAD_CAP];
    size_t length = 1;
    uint8_t type;
    if (!strcmp(command, "text") && cJSON_IsString(value)) {
        type = TOTET_UART_SET_TEXT;
        length = strlen(value->valuestring);
        if (length > DISPLAY_TEXT_CAP) return error(req, "400 Bad Request", "invalid_input");
        memcpy(data, value->valuestring, length);
    } else if (!strcmp(command, "power") && cJSON_IsBool(value)) {
        type = TOTET_UART_SET_POWER;
        data[0] = cJSON_IsTrue(value);
    } else if (!strcmp(command, "diagnostic") || !strcmp(command, "orientation") ||
               !strcmp(command, "glyph") || !strcmp(command, "timeline")) {
        uint32_t revision;
        if (!display_number(cJSON_GetObjectItemCaseSensitive(body,"revision"),UINT32_MAX,&revision))
            return error(req,"400 Bad Request","invalid_input");
        type=TOTET_UART_CONFIG_UPDATE;
        display_write_u32(data+1,revision);
        if (!strcmp(command,"timeline")) {
            data[0]=DISPLAY_STUDIO_TIMELINE;
            length=display_timeline(value,data);
            if (!length) return error(req,"400 Bad Request","invalid_input");
        } else {
            const bool orientation=!strcmp(command,"orientation");
            const bool glyph=!strcmp(command,"glyph");
            data[0]=orientation ? DISPLAY_STUDIO_SETTINGS : glyph ? DISPLAY_STUDIO_GLYPH : DISPLAY_STUDIO_DIAGNOSTIC;
            length=orientation ? 12 : glyph ? 10 : 6;
            if (!display_bytes(value,data+5,length-5)) return error(req,"400 Bad Request","invalid_input");
        }
    } else if (!strcmp(command, "pixels") || !strcmp(command, "mapping") ||
               !strcmp(command, "preset") || !strcmp(command, "playlist")) {
        const bool pixels = !strcmp(command, "pixels");
        const bool mapping = !strcmp(command, "mapping");
        uint32_t revision;
        if (!display_number(cJSON_GetObjectItemCaseSensitive(body,"revision"),UINT32_MAX,&revision))
            return error(req, "400 Bad Request", "invalid_input");
        type = TOTET_UART_CONFIG_UPDATE;
        display_write_u32(data+1,revision);
        if (pixels || mapping) {
            data[0] = pixels ? 2 : 1;
            length=5+(pixels ? 32 : 16);
            if (!display_bytes(value,data+5,length-5)) return error(req, "400 Bad Request", "invalid_input");
        } else if (!strcmp(command,"playlist")) {
            const int count=cJSON_GetArraySize(value);
            if (!cJSON_IsArray(value) || count<1 || count>DISPLAY_FRAME_CAP) return error(req,"400 Bad Request","invalid_input");
            data[0]=4; data[5]=(uint8_t)count;
            for (int i=0;i<count;++i) if (!display_bytes(cJSON_GetArrayItem(value,i),data+6+32*i,32))
                return error(req,"400 Bad Request","invalid_input");
            length=6+32*count;
        } else {
            uint32_t mode,brightness,speed;
            const char *text=string_field(value,"text");
            const cJSON *power=cJSON_GetObjectItemCaseSensitive(value,"power");
            if (!text || strlen(text)>DISPLAY_TEXT_CAP || !cJSON_IsBool(power) ||
                !display_number(cJSON_GetObjectItemCaseSensitive(value,"mode"),DISPLAY_MODE_COUNT-1,&mode) ||
                !display_number(cJSON_GetObjectItemCaseSensitive(value,"brightness"),15,&brightness) ||
                !display_number(cJSON_GetObjectItemCaseSensitive(value,"speed"),10,&speed) ||
                !display_bytes(cJSON_GetObjectItemCaseSensitive(value,"mapping"),data+9,16) ||
                !display_bytes(cJSON_GetObjectItemCaseSensitive(value,"pixels"),data+25,32)) {
                return error(req,"400 Bad Request","invalid_input");
            }
            data[0]=3; data[5]=mode; data[6]=brightness; data[7]=speed; data[8]=cJSON_IsTrue(power);
            length=57+strlen(text);
            memcpy(data+57,text,length-57);
        }
    } else {
        if (!strcmp(command, "mode")) type = TOTET_UART_SET_MODE;
        else if (!strcmp(command, "brightness")) type = TOTET_UART_SET_BRIGHTNESS;
        else if (!strcmp(command, "speed")) type = TOTET_UART_SET_SPEED;
        else return error(req, "400 Bad Request", "invalid_input");
        uint32_t number;
        if (!display_number(value,255,&number)) return error(req, "400 Bad Request", "invalid_input");
        data[0] = (uint8_t)number;
    }
    const esp_err_t status = display_master_queue(type,data,length);
    if (status==ESP_ERR_INVALID_ARG) return error(req, "400 Bad Request", "invalid_input");
    if (status!=ESP_OK) return error(req, "409 Conflict", "display_busy_or_offline");
    httpd_resp_set_status(req,"202 Accepted");
    return json(req,display_master_status());
}

static esp_err_t rgb_command(httpd_req_t *req,const cJSON *body)
{
    uint32_t mode, brightness, seconds;
    rgb_request_t settings={0};
    if (!display_number(cJSON_GetObjectItemCaseSensitive(body,"mode"),RGB_MIRROR,&mode))
        return error(req,"400 Bad Request","invalid_input");
    settings.mode=mode;
    if (mode!=RGB_OFF) {
        if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(body,"wired")) ||
            !display_number(cJSON_GetObjectItemCaseSensitive(body,"brightness"),100,&brightness) ||
            !display_number(cJSON_GetObjectItemCaseSensitive(body,"seconds"),3600,&seconds) ||
            !display_bytes(cJSON_GetObjectItemCaseSensitive(body,"color"),settings.color,3))
            return error(req,"400 Bad Request","invalid_input");
        settings.brightness=brightness;
        settings.seconds=seconds;
    }
    const esp_err_t result=rgb_light_request(&settings);
    if (result==ESP_ERR_INVALID_ARG) return error(req,"400 Bad Request","invalid_input");
    if (result!=ESP_OK) return error(req,"503 Service Unavailable","not_implemented");
    httpd_resp_set_status(req,"202 Accepted");
    return ok(req);
}

static esp_err_t game_command(httpd_req_t *req,const cJSON *body)
{
    uint8_t data[2];
    if (!display_bytes(cJSON_GetObjectItemCaseSensitive(body,"command"),data,sizeof(data)))
        return error(req,"400 Bad Request","invalid_input");
    const esp_err_t result=display_master_queue(TOTET_UART_GAME_COMMAND,data,sizeof(data));
    if (result==ESP_ERR_INVALID_ARG) return error(req,"400 Bad Request","invalid_input");
    if (result!=ESP_OK) return error(req,"409 Conflict","display_busy_or_offline");
    httpd_resp_set_status(req,"202 Accepted");
    return json(req,display_master_status());
}

static esp_err_t automation_command(httpd_req_t *req,const cJSON *body)
{
    uint32_t trigger, threshold, view, brightness, seconds;
    automation_rule_t rule={0};
    if (!display_number(cJSON_GetObjectItemCaseSensitive(body,"trigger"),AUTO_STA_DOWN,&trigger))
        return error(req,"400 Bad Request","invalid_input");
    rule.trigger=trigger;
    if (trigger!=AUTO_OFF) {
        if (trigger==AUTO_COLOR_RED ||
            !display_number(cJSON_GetObjectItemCaseSensitive(body,"threshold"),1000,&threshold) ||
            !display_number(cJSON_GetObjectItemCaseSensitive(body,"view"),IOT_VIEW_CYCLE,&view) ||
            !display_number(cJSON_GetObjectItemCaseSensitive(body,"brightness"),25,&brightness) ||
            !display_number(cJSON_GetObjectItemCaseSensitive(body,"seconds"),60,&seconds) ||
            !display_bytes(cJSON_GetObjectItemCaseSensitive(body,"color"),rule.rgb.color,3))
            return error(req,"400 Bad Request","invalid_input");
        rule.threshold=threshold;
        rule.view=view;
        rule.rgb.mode=RGB_STATIC;
        rule.rgb.brightness=brightness;
        rule.rgb.seconds=seconds;
    }
    const esp_err_t result=automation_request(&rule);
    if (result==ESP_ERR_INVALID_ARG) return error(req,"400 Bad Request","invalid_input");
    if (result!=ESP_OK) return error(req,"503 Service Unavailable","not_implemented");
    httpd_resp_set_status(req,"202 Accepted");
    return ok(req);
}

static esp_err_t peripheral_config(httpd_req_t *req,const cJSON *body)
{
    const cJSON *command=cJSON_GetObjectItemCaseSensitive(body,"command");
    uint8_t data[12];
    const int size=cJSON_GetArraySize(command);
    if (size<1 || size>(int)sizeof(data) || !display_bytes(command,data,size))
        return error(req,"400 Bad Request","invalid_input");
    if (data[0]>=IOT_CONFIG_VISION || (data[0]==IOT_CONFIG_ENABLE && size>1 && data[1]==IOT_COLOR) ||
        data[0]==IOT_CONFIG_COLOR_WHITE || data[0]==IOT_CONFIG_COLOR_BLACK)
        return error(req,"400 Bad Request","removed_module");
    if ((data[0]==IOT_CONFIG_ENABLE && size==3 && data[2] &&
         !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(body,"wired"))))
        return error(req,"400 Bad Request","invalid_input");
    const esp_err_t result=display_master_queue(TOTET_UART_IOT_CONFIG,data,size);
    if (result==ESP_ERR_INVALID_ARG) return error(req,"400 Bad Request","invalid_input");
    if (result!=ESP_OK) return error(req,"409 Conflict","display_busy_or_offline");
    httpd_resp_set_status(req,"202 Accepted");
    return json(req,display_master_status());
}

static struct {
    int64_t heartbeat;
    unsigned revision;
    int model;
    bool wanted;
    char phase[32];
} bridge_ui;

static esp_err_t bridge_state(httpd_req_t *req)
{
    cJSON *status = cJSON_CreateObject();
    bool online = bridge_ui.heartbeat && esp_timer_get_time() - bridge_ui.heartbeat < 12000000;
    cJSON_AddBoolToObject(status, "online", online);
    cJSON_AddBoolToObject(status, "wanted", bridge_ui.wanted);
    cJSON_AddNumberToObject(status, "model", bridge_ui.model);
    cJSON_AddNumberToObject(status, "revision", bridge_ui.revision);
    cJSON_AddStringToObject(status, "phase", online ? bridge_ui.phase : "agent_offline");
    return json(req, status);
}

static esp_err_t bridge_control(httpd_req_t *req, const cJSON *body)
{
    const char *command = string_field(body, "command");
    if (!command) return error(req, "400 Bad Request", "invalid_input");
    if (!strcmp(command, "model")) {
        const cJSON *model = cJSON_GetObjectItemCaseSensitive(body, "model");
        if (!cJSON_IsNumber(model) || model->valueint != model->valuedouble ||
            model->valueint < 0 || model->valueint > 10) return error(req, "400 Bad Request", "invalid_model");
        bridge_ui.model = model->valueint;
    } else if (!strcmp(command, "start") || !strcmp(command, "retry")) {
        bridge_ui.wanted = true;
        bridge_ui.revision++;
    } else if (!strcmp(command, "stop")) {
        bridge_ui.wanted = false;
        bridge_ui.revision++;
    } else {
        return error(req, "400 Bad Request", "invalid_input");
    }
    return bridge_state(req);
}

static esp_err_t bridge_write(httpd_req_t *req, const char *route, const cJSON *body)
{
    if (!strcmp(route, "bridge/sync")) {
        const char *phase = string_field(body, "phase");
        if (!phase || !*phase || strlen(phase) >= sizeof(bridge_ui.phase) ||
            strspn(phase, "abcdefghijklmnopqrstuvwxyz0123456789_") != strlen(phase))
            return error(req, "400 Bad Request", "invalid_phase");
        strcpy(bridge_ui.phase, phase);
        bridge_ui.heartbeat = esp_timer_get_time();
        return bridge_state(req);
    }
    const char *command = string_field(body, "command");
    if (command) {
        bool allowed = !strcmp(command, "stop") || !strcmp(command, "ai_stop") || !strcmp(command, "unload");
        if (bridge_ui.wanted) {
            allowed |= !strcmp(command, "lan_start") || !strcmp(command, "upload") || !strcmp(command, "ai");
        }
        if (allowed) {
            // The agent may only control the LAN backend.
            cJSON *status = vision_status(false);
            const char *source = status ? string_field(status, "source") : NULL;
            bool usb_active = source && !strcmp(source,"usb") &&
                cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(status,"wanted")) &&
                cJSON_GetObjectItemCaseSensitive(status,"wanted")->valueint;
            cJSON_Delete(status);
            if (usb_active) return error(req,"409 Conflict","usb_active");
            const char *reason = vision_command(body);
            return reason ? error(req, "409 Conflict", reason) : ok(req);
        }
    }
    return error(req, "403 Forbidden", "bridge_scope");
}

static esp_err_t handle_write(httpd_req_t *req, const char *route, const cJSON *body)
{
    if (!strcmp(route,"bridge/control")) return bridge_control(req, body);
    if (!strcmp(route,"bridge/sync") || !strcmp(route,"bridge/vision")) return bridge_write(req, route, body);
    if (!strcmp(route,"vision/control")) {
        const char *reason=vision_command(body);
        return reason ? error(req,"409 Conflict",reason) : ok(req);
    }
    if (strcmp(route, "auth/setup") == 0) return authenticate(req, body, true, false);
    if (strcmp(route, "auth/login") == 0) return authenticate(req, body, false, false);
    if (strcmp(route, "bridge/login") == 0) return authenticate(req, body, false, true);
    if (strcmp(route, "auth/logout") == 0) {
        security_close();
        httpd_resp_set_hdr(req, "Set-Cookie", "totet_sid=; Path=/api/v1; Max-Age=0; HttpOnly; SameSite=Strict");
        return ok(req);
    }
    if (strcmp(route, "config") == 0) return save_config(req, body);
    if (strcmp(route, "display/command") == 0) return display_command(req, body);
    if (strcmp(route, "iot/rgb") == 0) return rgb_command(req,body);
    if (strcmp(route, "iot/automation") == 0) return automation_command(req,body);
    if (strcmp(route, "iot/game") == 0) return game_command(req,body);
    if (strcmp(route, "iot/config") == 0) return peripheral_config(req,body);
    if (dns_service_available()) {
        if (strcmp(route, "dns/upstreams") == 0) {
            uint32_t addresses[2];
            const char *source = string_field(body, "source");
            if (!source || (strcmp(source, "dhcp") && strcmp(source, "manual")) ||
                !read_upstream(body, "primary", &addresses[0]) || !read_upstream(body, "secondary", &addresses[1]) ||
                (!strcmp(source, "manual") && (!addresses[0] || addresses[0] == addresses[1])) ||
                (!strcmp(source, "dhcp") && (addresses[0] || addresses[1]))) {
                return error(req, "400 Bad Request", "invalid_input");
            }
            if (dns_service_set_upstreams(addresses) != ESP_OK) return error(req, "500 Internal Server Error", "storage_error");
            return json(req, dns_service_upstreams());
        }
        if (strcmp(route, "dns/blocklist/rollback") == 0) {
            return rule_response(req, dns_service_rollback_compact());
        }
        if (strcmp(route, "dns/cache/clear") == 0) {
            dns_service_clear_cache();
            return ok(req);
        }
        if (strcmp(route, "dns/pause") == 0) {
            const cJSON *seconds = cJSON_GetObjectItemCaseSensitive(body, "seconds");
            if (!cJSON_IsNumber(seconds) || seconds->valuedouble != seconds->valueint ||
                seconds->valueint < 0 || seconds->valueint > 86400) {
                return error(req, "400 Bad Request", "invalid_input");
            }
            dns_service_pause((uint32_t)seconds->valueint);
            return ok(req);
        }
        const bool allow = strcmp(route, "dns/whitelist") == 0;
        if (allow || strcmp(route, "dns/blacklist") == 0) {
            const char *domain = string_field(body, "domain");
            const char *mode = string_field(body, "mode");
            const char *operation = string_field(body, "operation");
            if (!domain ||
                (cJSON_HasObjectItem(body, "mode") && (!mode || (strcmp(mode, "exact") && strcmp(mode, "suffix")))) ||
                (cJSON_HasObjectItem(body, "operation") && (!operation || (strcmp(operation, "add") && strcmp(operation, "remove"))))) {
                return error(req, "400 Bad Request", "invalid_input");
            }
            return rule_response(req, dns_service_edit_rule(allow, domain, mode && strcmp(mode, "suffix") == 0,
                                                            operation && strcmp(operation, "remove") == 0));
        }
    }
    if (strcmp(route, "system/reset") == 0) {
        if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(body, "confirm"))) {
            return error(req, "400 Bad Request", "invalid_input");
        }
        if ((dns_service_available() && dns_service_reset_rules() != ESP_OK) || config_reset() != ESP_OK) return error(req, "500 Internal Server Error", "storage_error");
        security_close();
        security_bridge_close();
        esp_err_t sent = ok(req);
        system_schedule_restart();
        return sent;
    }
    if (strcmp(route, "wifi/scan") == 0) {
        if (wifi_request_scan() != ESP_OK) return error(req, "429 Too Many Requests", "rate_limited");
        return json(req, wifi_scan_results());
    }
    if (known_unavailable(route, true)) return error(req, "501 Not Implemented", "not_implemented");
    return error(req, "404 Not Found", "not_found");
}

static esp_err_t parse_and_write(httpd_req_t *req, const char *route)
{
    if (req->content_len > MAX_BODY) return error(req, "413 Payload Too Large", "request_too_large");
    char type[64];
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strncasecmp(type, "application/json", 16) || (type[16] != 0 && type[16] != ';')) {
        return error(req, "415 Unsupported Media Type", "json_required");
    }
    char *raw = malloc(req->content_len + 1);
    if (!raw) return error(req, "500 Internal Server Error", "out_of_memory");
    const size_t read = read_body(req, raw);
    raw[read] = 0;
    cJSON *body = NULL;
    if (read == req->content_len && !memchr(raw, 0, read) && !strstr(raw, "\\u0000")) {
        body = cJSON_ParseWithLengthOpts(raw, read + 1, NULL, true);
    }
    mbedtls_platform_zeroize(raw, read);
    free(raw);
    if (!cJSON_IsObject(body)) {
        cJSON_Delete(body);
        return error(req, "400 Bad Request", "invalid_input");
    }
    bool duplicate = false;
    const cJSON *field;
    cJSON_ArrayForEach(field, body) {
        if (cJSON_GetObjectItemCaseSensitive(body, field->string) != field) duplicate = true;
    }
    esp_err_t result = duplicate ? error(req, "400 Bad Request", "invalid_input") :
                                   handle_write(req, route, body);
    cJSON *secret = cJSON_GetObjectItemCaseSensitive(body, "password");
    if (cJSON_IsString(secret)) mbedtls_platform_zeroize(secret->valuestring, strlen(secret->valuestring));
    secret = cJSON_GetObjectItemCaseSensitive(body, "wifi_password");
    if (cJSON_IsString(secret)) mbedtls_platform_zeroize(secret->valuestring, strlen(secret->valuestring));
    cJSON_Delete(body);
    return result;
}

static esp_err_t api(httpd_req_t *req)
{
    security_headers(req);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    char host[80];
    if (!valid_host(req, host)) return error(req, "403 Forbidden", "host_rejected");
    const char *route = req->uri + strlen(API);
    char agent_auth[sizeof("Bearer ") + HUB_TOKEN_LEN];
    const bool agent_route = !strcmp(route,"bridge/sync") || !strcmp(route,"bridge/vision") ||
                             !strcmp(route,"bridge/chunk") || !strcmp(route,"bridge/vision_status");
    if (agent_route) {
        if (httpd_req_get_hdr_value_str(req,"Authorization",agent_auth,sizeof(agent_auth)) != ESP_OK ||
            strncmp(agent_auth,"Bearer ",7) || !security_bridge_matches(agent_auth+7))
            return error(req,"401 Unauthorized","bridge_auth_required");
        if (req->method == HTTP_GET && !strcmp(route,"bridge/vision_status")) return json(req,vision_status(false));
        if (req->method != HTTP_POST || !valid_origin(req,host)) return error(req,"403 Forbidden","bridge_scope");
        if (!strcmp(route,"bridge/chunk")) {
            if (!bridge_ui.wanted) return error(req,"409 Conflict","camera_stopped");
            return vision_chunk(req)?ok(req):error(req,"400 Bad Request","model_rejected");
        }
        if (!strcmp(route,"bridge/sync") || !strcmp(route,"bridge/vision")) return parse_and_write(req,route);
        return error(req,"403 Forbidden","bridge_scope");
    }
    const bool signed_in = authenticated(req);
    if (req->method == HTTP_GET && strcmp(route, "auth/session") == 0) return auth_info(req, signed_in);
    const bool enrollment = req->method == HTTP_POST &&
        (strcmp(route, "auth/setup") == 0 || strcmp(route, "auth/login") == 0 ||
         strcmp(route, "bridge/login") == 0);
    if (!signed_in && !enrollment) return error(req, "401 Unauthorized", "authentication_required");
    if (req->method == HTTP_GET && !strcmp(route,"bridge/state")) return bridge_state(req);
    if (req->method == HTTP_GET) return handle_read(req, route);
    if (!valid_origin(req, host)) return error(req, "403 Forbidden", "origin_rejected");
    char csrf[HUB_CSRF_LEN + 1];
    if (!enrollment && (httpd_req_get_hdr_value_str(req, "X-CSRF-Token", csrf, sizeof(csrf)) != ESP_OK ||
                        !security_csrf_matches(csrf))) {
        return error(req, "403 Forbidden", "csrf_rejected");
    }
    if (!strcmp(route,"vision/chunk")) return vision_chunk(req)?ok(req):error(req,"400 Bad Request","model_rejected");
    if (strcmp(route, "dns/blocklist/update") == 0) return import_rules(req);
    if (strcmp(route, "dns/blocklist/compact") == 0) return import_compact(req);
    return parse_and_write(req, route);
}

static esp_err_t asset(httpd_req_t *req)
{
    security_headers(req);
    char host[80];
    if (!valid_host(req, host)) return error(req, "403 Forbidden", "host_rejected");
    for (size_t i = 0; i < sizeof(hub_assets)/sizeof(*hub_assets); ++i) {
        const hub_asset_t *file = &hub_assets[i];
        if (strcmp(req->uri, file->path) == 0) {
            httpd_resp_set_type(req, file->content_type);
            httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
            httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
            return httpd_resp_send(req, (const char *)file->data, file->length);
        }
    }
    return error(req, "404 Not Found", "not_found");
}

esp_err_t web_start(void)
{
    vision_init();
    auth_jobs = xQueueCreate(1, sizeof(auth_job_t *));
    TaskHandle_t auth_task;
    if (!auth_jobs || xTaskCreate(auth_worker, "hub_auth", 6144, NULL, tskIDLE_PRIORITY + 1, &auth_task) != pdPASS) {
        if (auth_jobs) vQueueDelete(auth_jobs);
        return ESP_ERR_NO_MEM;
    }
    httpd_handle_t server;
    httpd_config_t options = HTTPD_DEFAULT_CONFIG();
    options.uri_match_fn = httpd_uri_match_wildcard;
    options.stack_size = 8192;
    options.lru_purge_enable = true;
    options.recv_wait_timeout = 2;
    options.send_wait_timeout = 2;
    esp_err_t err = httpd_start(&server, &options);
    if (err != ESP_OK) {
        vTaskDelete(auth_task);
        vQueueDelete(auth_jobs);
        return err;
    }
    const httpd_uri_t handlers[] = {
        {.uri = API "*", .method = HTTP_GET, .handler = api},
        {.uri = API "*", .method = HTTP_POST, .handler = api},
        {.uri = "/*", .method = HTTP_GET, .handler = asset},
    };
    for (size_t i = 0; i < sizeof(handlers)/sizeof(*handlers); ++i) {
        err = httpd_register_uri_handler(server, &handlers[i]);
        if (err != ESP_OK) {
            httpd_stop(server);
            vTaskDelete(auth_task);
            vQueueDelete(auth_jobs);
            return err;
        }
    }
    return ESP_OK;
}


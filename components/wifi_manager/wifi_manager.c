#include "wifi_manager.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "clock_sync_retry.h"
#include <time.h>
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mdns.h"
#include "system_manager.h"
#include "wifi_recovery.h"

#define SCAN_MAX 20
#define SCAN_GAP_US 20000000
#define MDNS_NAME "totet-hub"
static esp_netif_t *sta, *ap;
static QueueHandle_t connection_events;
static SemaphoreHandle_t scan_lock;
static bool configured, trial_at_boot;
static void (*on_policy_changed)(bool, bool);
static atomic_bool online, ap_enabled, event_overflow, mdns_active;
static atomic_int wifi_phase, last_disconnect_reason;
static bool scan_running;
static uint16_t scan_count;
static int64_t last_scan;
static wifi_ap_record_t scan_records[SCAN_MAX];

typedef struct {
    wifi_transition_t event;
    uint8_t reason;
    esp_ip4_addr_t address;
} connection_event_t;

static void scan_complete(void)
{
    xSemaphoreTake(scan_lock, portMAX_DELAY);
    uint16_t available = SCAN_MAX;
    if (esp_wifi_scan_get_ap_records(&available, scan_records) != ESP_OK) {
        esp_wifi_clear_ap_list();
        available = 0;
    }
    scan_count = available;
    scan_running = false;
    xSemaphoreGive(scan_lock);
}

static void wifi_event(void *ctx, esp_event_base_t base, int32_t id, void *data)
{
    connection_event_t event = {0};
    if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        scan_complete();
        return;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        event.event = WIFI_ASSOCIATED;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        atomic_store(&online, false);
        event.event = WIFI_DISCONNECTED;
        if (data) event.reason = ((const wifi_event_sta_disconnected_t *)data)->reason;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *got = data;
        if (!got || got->esp_netif != sta || !got->ip_info.ip.addr) return;
        event.event = WIFI_GOT_IP;
        event.address = got->ip_info.ip;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP) {
        atomic_store(&online, false);
        event.event = WIFI_LOST_IP;
    } else {
        return;
    }
    if (xQueueSend(connection_events, &event, 0) != pdTRUE) atomic_store(&event_overflow, true);
}

static void connection_worker(void *arg)
{
    wifi_recovery_t state;
    wifi_recovery_begin(&state, esp_timer_get_time() / 1000, configured, trial_at_boot);
    bool ntp_started = false;
    bool clock_reported = false;
    clock_sync_retry_t clock_retry={0};
    bool rollback_waiting = false;
    int64_t rollback_retry = 0;
    for (;;) {
        connection_event_t event;
        const bool received = xQueueReceive(connection_events, &event, pdMS_TO_TICKS(200)) == pdTRUE;
        const int64_t now = esp_timer_get_time() / 1000;
        if (atomic_exchange(&event_overflow, false)) {
            xQueueReset(connection_events);
            wifi_recovery_event(&state, WIFI_DISCONNECTED, now);
            (void)esp_wifi_disconnect();
            system_record("wifi_event_overflow");
        } else if (received) {
            wifi_recovery_event(&state, event.event, now);
            if (event.event == WIFI_ASSOCIATED) system_record("wifi_associated_waiting_dhcp");
            if (event.event == WIFI_LOST_IP) system_record("wifi_lost_ip");
            if (event.event == WIFI_DISCONNECTED) {
                atomic_store(&last_disconnect_reason, event.reason);
                ESP_LOGW("totet_wifi", "STA disconnected, reason=%u", event.reason);
                system_record("wifi_disconnected");
            }
            if (event.event == WIFI_GOT_IP && state.leased) {
                printf("TOTET STA IPv4: " IPSTR "\n", IP2STR(&event.address));
                system_record("wifi_connected");
                if (!atomic_load(&mdns_active) && mdns_init() == ESP_OK) {
                    if (mdns_hostname_set(MDNS_NAME) == ESP_OK &&
                        mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0) == ESP_OK) {
                        atomic_store(&mdns_active, true);
                    } else {
                        mdns_free();
                    }
                }
            }
        }

        const wifi_action_t action = wifi_recovery_tick(&state, now);
        if (state.phase != WIFI_READY && !atomic_load(&ap_enabled) &&
            esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK) {
            atomic_store(&ap_enabled, true);
            system_record("wifi_recovery_ap_active");
        }
        switch (action) {
        case WIFI_CONNECT:
            if (esp_wifi_connect() != ESP_OK) wifi_recovery_event(&state, WIFI_DISCONNECTED, now);
            break;
        case WIFI_DISCONNECT:
            system_record("wifi_connection_deadline");
            (void)esp_wifi_disconnect();
            break;
        case WIFI_PROMOTE: {
            hub_config_t saved;
            if (config_finish_wifi(true, &saved) == ESP_OK) {
                wifi_recovery_promoted(&state);
                if (on_policy_changed) on_policy_changed(saved.dns_enabled, saved.dns_logging);
                explicit_bzero(&saved, sizeof(saved));
                system_record("wifi_trial_accepted");
            }
            break;
        }
        case WIFI_ROLLBACK:
            (void)esp_wifi_disconnect();
            rollback_waiting = true;
            system_record("wifi_trial_rollback");
            break;
        case WIFI_CLOSE_AP:
            if (esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK) atomic_store(&ap_enabled, false);
            break;
        default: break;
        }
        if (rollback_waiting && now >= rollback_retry) {
            rollback_retry = now + 1000;
            if (config_finish_wifi(false, NULL) == ESP_OK) {
                rollback_waiting = false;
                system_schedule_restart();
            }
        }
        atomic_store(&online, state.leased);
        atomic_store(&wifi_phase, state.phase);
        const bool synchronized=time(NULL)>=1704067200;
        if (synchronized && !clock_reported) {
            clock_reported=true;
            system_record("clock_synchronized");
        }
        const clock_ntp_server_t server=clock_sync_next(&clock_retry,state.leased,synchronized,now);
        if (server!=CLOCK_NTP_WAIT) {
            if (ntp_started) esp_netif_sntp_deinit();
            const bool primary=server==CLOCK_NTP_POOL;
            const esp_sntp_config_t config=ESP_NETIF_SNTP_DEFAULT_CONFIG(primary ? "pool.ntp.org" : "time.windows.com");
            ntp_started=esp_netif_sntp_init(&config)==ESP_OK;
            system_record(!ntp_started ? "clock_sntp_init_failed" : primary ? "clock_sntp_pool" : "clock_sntp_fallback");
        }
    }
}

esp_err_t wifi_start(const hub_config_t *config, bool trial, void (*policy_changed)(bool, bool))
{
    sta = esp_netif_create_default_wifi_sta();
    ap = esp_netif_create_default_wifi_ap();
    scan_lock = xSemaphoreCreateMutex();
    connection_events = xQueueCreate(12, sizeof(connection_event_t));
    if (!sta || !ap || !scan_lock || !connection_events) {
        return ESP_ERR_NO_MEM;
    }
    ESP_ERROR_CHECK(esp_netif_set_hostname(sta, config->hostname));
    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    configured = config->wifi_ssid[0] != 0;
    trial_at_boot = trial;
    on_policy_changed = policy_changed;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    wifi_config_t setup = {0};
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    snprintf((char *)setup.ap.ssid, sizeof(setup.ap.ssid), "TOTET-SETUP-%02X%02X", mac[4], mac[5]);
    setup.ap.channel = 1;
    setup.ap.max_connection = 2;
    setup.ap.authmode = WIFI_AUTH_WPA2_PSK;
    setup.ap.pmf_cfg.capable = true;
    if (configured) {
        wifi_config_t station = {0};
        memcpy(station.sta.ssid, config->wifi_ssid, sizeof(station.sta.ssid));
        memcpy(station.sta.password, config->wifi_password, sizeof(config->wifi_password));
        station.sta.threshold.authmode = config->wifi_password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
        station.sta.pmf_cfg.capable = true;
        const esp_err_t saved = esp_wifi_set_config(WIFI_IF_STA, &station);
        explicit_bzero(&station, sizeof(station));
        if (saved != ESP_OK) {
            ESP_LOGW("totet_wifi", "STA configuration rejected by driver (0x%x)", (unsigned)saved);
            if (!trial) configured = false;
        }
    }
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, wifi_event, NULL));
    // Start the PHY before drawing the provisioning key from its entropy source.
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    uint8_t entropy[10];
    esp_fill_random(entropy, sizeof(entropy));
    const bool retained_key = config_recovery_key(entropy) == ESP_OK;
    for (size_t i = 0; i < sizeof(entropy); ++i) {
        snprintf((char *)setup.ap.password + 2 * i, 3, "%02x", entropy[i]);
    }
    ESP_ERROR_CHECK(esp_wifi_stop());
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &setup));
    ESP_ERROR_CHECK(esp_wifi_start());
#if defined(TOTET_WIFI_PERF_MIN) || defined(TOTET_WIFI_PERF_NONE)
#ifdef TOTET_WIFI_PERF_NONE
    const wifi_ps_type_t performance_mode = WIFI_PS_NONE;
#else
    const wifi_ps_type_t performance_mode = WIFI_PS_MIN_MODEM;
#endif
    const esp_err_t ps_result = esp_wifi_set_ps(performance_mode);
    if (ps_result != ESP_OK) ESP_LOGW("totet_wifi", "Power-save profile failed: %s", esp_err_to_name(ps_result));
#endif
    atomic_store(&ap_enabled, true);
    // Local provisioning display only. The event log and REST API never contain the key.
    printf("\nTOTET setup Wi-Fi: %s\n%s WPA2 key: %s\nOpen http://192.168.4.1/\n\n",
           (const char *)setup.ap.ssid, retained_key ? "Recovery" : "One-boot", (const char *)setup.ap.password);
    explicit_bzero(entropy, sizeof(entropy));
    explicit_bzero(&setup, sizeof(setup));
    if (xTaskCreate(connection_worker, "hub_wifi", 4096, NULL, 4, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    system_record("setup_ap_started");
    return ESP_OK;
}

static bool interface_ip(esp_netif_t *netif, char out[16])
{
    esp_netif_ip_info_t info;
    if (esp_netif_get_ip_info(netif, &info) != ESP_OK || !info.ip.addr) {
        return false;
    }
    snprintf(out, 16, IPSTR, IP2STR(&info.ip));
    return true;
}

bool wifi_host_allowed(const char *host)
{
    char address[16];
    return (atomic_load(&online) && interface_ip(sta, address) &&
            (strcmp(host, address) == 0 || (atomic_load(&mdns_active) && strcmp(host, MDNS_NAME ".local") == 0)))
        || (atomic_load(&ap_enabled) && interface_ip(ap, address) && strcmp(host, address) == 0);
}

cJSON *wifi_status(void)
{
    char address[16];
    const bool connected = atomic_load(&online);
    const bool provision = !connected && atomic_load(&ap_enabled);
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "state", connected ? "online" : provision ? "ap" : "offline");
    wifi_ps_type_t ps;
    if (esp_wifi_get_ps(&ps) == ESP_OK) {
        cJSON_AddStringToObject(root, "power_save", ps == WIFI_PS_NONE ? "none" :
                                ps == WIFI_PS_MIN_MODEM ? "min_modem" : "max_modem");
    } else cJSON_AddNullToObject(root, "power_save");
    const char *phases[] = {"recovery", "retry", "association_auth", "dhcp", "handoff", "online"};
    cJSON_AddStringToObject(root, "phase", phases[atomic_load(&wifi_phase)]);
    cJSON_AddBoolToObject(root, "ap_active", atomic_load(&ap_enabled));
    cJSON_AddBoolToObject(root, "pending", config_read_wifi_trial(NULL));
    cJSON_AddBoolToObject(root, "rolled_back", config_wifi_rolled_back());
    const int reason = atomic_load(&last_disconnect_reason);
    if (reason) cJSON_AddNumberToObject(root, "disconnect_reason", reason);
    else cJSON_AddNullToObject(root, "disconnect_reason");
    if ((connected || provision) && interface_ip(connected ? sta : ap, address)) {
        cJSON_AddStringToObject(root, "ip", address);
    } else {
        cJSON_AddNullToObject(root, "ip");
    }
    wifi_ap_record_t info;
    if (connected && esp_wifi_sta_get_ap_info(&info) == ESP_OK) {
        cJSON_AddNumberToObject(root, "rssi_dbm", info.rssi);
        cJSON_AddStringToObject(root, "ssid", (const char *)info.ssid);
    } else {
        cJSON_AddNullToObject(root, "rssi_dbm");
        cJSON_AddNullToObject(root, "ssid");
    }
    return root;
}

esp_err_t wifi_request_scan(void)
{
    xSemaphoreTake(scan_lock, portMAX_DELAY);
    int64_t now = esp_timer_get_time();
    if (scan_running || (last_scan && now - last_scan < SCAN_GAP_US)) {
        xSemaphoreGive(scan_lock);
        return ESP_ERR_INVALID_STATE;
    }
    wifi_scan_config_t cfg = {.scan_type = WIFI_SCAN_TYPE_ACTIVE,
                              .scan_time.active = {.min = 30, .max = 85}};
    esp_err_t err = esp_wifi_scan_start(&cfg, false);
    if (err == ESP_OK) {
        scan_running = true;
        last_scan = now;
    }
    xSemaphoreGive(scan_lock);
    return err;
}

static const char *auth_name(wifi_auth_mode_t mode)
{
    switch (mode) {
    case WIFI_AUTH_OPEN: return "Open";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2 Enterprise";
    default: return "Other";
    }
}

cJSON *wifi_scan_results(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *items = cJSON_AddArrayToObject(root, "items");
    xSemaphoreTake(scan_lock, portMAX_DELAY);
    cJSON_AddBoolToObject(root, "in_progress", scan_running);
    for (uint16_t i = 0; i < scan_count; ++i) {
        const wifi_ap_record_t *record = &scan_records[i];
        cJSON *item = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(items, item)) {
            cJSON_Delete(item);
            break;
        }
        char bssid[18];
        snprintf(bssid, sizeof(bssid), MACSTR, MAC2STR(record->bssid));
        cJSON_AddStringToObject(item, "ssid", (const char *)record->ssid);
        cJSON_AddStringToObject(item, "bssid", bssid);
        cJSON_AddNumberToObject(item, "rssi_dbm", record->rssi);
        cJSON_AddNumberToObject(item, "channel", record->primary);
        cJSON_AddStringToObject(item, "security", auth_name(record->authmode));
    }
    xSemaphoreGive(scan_lock);
    return root;
}


bool wifi_dns_network(wifi_dns_network_t *network)
{
    esp_netif_ip_info_t ip;
    if (!atomic_load(&online) || esp_netif_get_ip_info(sta, &ip) != ESP_OK || !ip.ip.addr) return false;
    *network = (wifi_dns_network_t){.address = ip.ip.addr, .mask = ip.netmask.addr};
    for (unsigned i = 0; i < 2; ++i) {
        esp_netif_dns_info_t server = {0};
        if (esp_netif_get_dns_info(sta, i ? ESP_NETIF_DNS_BACKUP : ESP_NETIF_DNS_MAIN, &server) == ESP_OK &&
            server.ip.type == ESP_IPADDR_TYPE_V4 && server.ip.u_addr.ip4.addr != network->upstream[0]) {
            network->upstream[i] = server.ip.u_addr.ip4.addr;
        }
    }
    return atomic_load(&online);
}

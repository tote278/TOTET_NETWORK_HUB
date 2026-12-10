#include "config_manager.h"
#include "dns_service.h"
#include "display_master.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "rgb_light.h"
#include <string.h>
#include "system_manager.h"
#include "web_server.h"
#include "wifi_manager.h"

static void apply_dns_policy(bool enabled, bool logging)
{
    if (dns_service_available()) dns_service_configure(enabled, logging);
}

void app_main(void)
{
    esp_err_t err = config_init();
    if (err != ESP_OK) {
        ESP_LOGE("totet", "Configuration unavailable (%s)", esp_err_to_name(err));
        return;
    }
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    system_start();
    hub_config_t config, wifi;
    config_read(&config);
    wifi = config;
    const bool trial = config_read_wifi_trial(&wifi);
    ESP_ERROR_CHECK(wifi_start(&wifi, trial, apply_dns_policy));
    explicit_bzero(&wifi, sizeof(wifi));
    const esp_err_t dns = dns_service_start(config.dns_enabled, config.dns_logging);
    explicit_bzero(&config, sizeof(config));
    if (dns != ESP_OK) {
        ESP_LOGE("totet", "DNS service could not start");
    }
    if (display_master_start() != ESP_OK) ESP_LOGW("totet", "Display UART unavailable");
    if (rgb_light_start() != ESP_OK) ESP_LOGW("totet", "RGB service unavailable");
    ESP_ERROR_CHECK(web_start());
}


#include "rgb_light.h"
#include "display_master.h"
#include "wifi_manager.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <string.h>

static const int pins[]={8,9,10};
static QueueHandle_t requests, rules;
static TaskHandle_t worker;
static portMUX_TYPE status_lock=portMUX_INITIALIZER_UNLOCKED;
static bool active, fault;
static uint8_t commanded[3];
static automation_rule_t published_rule;
static uint32_t automation_fires;
static bool automation_display_queued;

static bool evaluate(const automation_rule_t *rule,auto_edge_t *edge,uint64_t now,bool *display_queued)
{
    const bool network_trigger=rule->trigger==AUTO_STA_DOWN;
    wifi_dns_network_t network;
    iot_sample_t sample={0};
    const bool fresh=display_master_sample(&sample);
    const auto_input_t input={.sta_online=!network_trigger || wifi_dns_network(&network),
        .environment_valid=fresh && (sample.valid&IOT_ENVIRONMENT), .temperature=sample.temperature_tenths,
        .humidity=sample.humidity_tenths, .color_valid=fresh && (sample.valid&IOT_COLOR) && sample.color_calibrated,
        .color_red=!strcmp(iot_color_label(sample.rgb),"RED")};
    if (!automation_step(rule,edge,&input,now)) return false;
    *display_queued=false;
    if (rule->view && fresh && sample.game_state==0) {
        const uint8_t data[]={IOT_CONFIG_VIEW,rule->view,rule->rgb.seconds};
        *display_queued=display_master_queue(TOTET_UART_IOT_CONFIG,data,sizeof(data))==ESP_OK;
    }
    return true;
}

static void shutdown(unsigned count)
{
    for (unsigned i=0;i<count;++i) (void)ledc_stop(LEDC_LOW_SPEED_MODE,i,0);
    for (unsigned i=0;i<3;++i) {
        (void)gpio_reset_pin(pins[i]);
        (void)gpio_set_pull_mode(pins[i],GPIO_FLOATING);
    }
}

static bool install(void)
{
    const ledc_timer_config_t timer={.speed_mode=LEDC_LOW_SPEED_MODE,.timer_num=LEDC_TIMER_0,
        .duty_resolution=LEDC_TIMER_8_BIT,.freq_hz=2000,.clk_cfg=LEDC_AUTO_CLK};
    if (ledc_timer_config(&timer)!=ESP_OK) return false;
    for (unsigned i=0;i<3;++i) {
        const ledc_channel_config_t channel={.gpio_num=pins[i],.speed_mode=LEDC_LOW_SPEED_MODE,
            .channel=i,.timer_sel=LEDC_TIMER_0,.duty=0};
        if (ledc_channel_config(&channel)!=ESP_OK) { shutdown(i); return false; }
    }
    return true;
}

static void rgb_task(void *unused)
{
    (void)unused;
    rgb_request_t current={0};
    automation_rule_t rule={0};
    auto_edge_t edge={0};
    uint64_t started=0;
    uint64_t last_evaluated=0;
    bool setup=false, automatic=false;
    for (;;) {
        const TickType_t interval=setup ? pdMS_TO_TICKS(50) : rule.trigger ? pdMS_TO_TICKS(250) : portMAX_DELAY;
        ulTaskNotifyTake(pdTRUE,interval);
        const uint64_t now=(uint64_t)esp_timer_get_time()/1000;
        if (xQueueReceive(rules,&rule,0)==pdTRUE) {
            edge=(auto_edge_t){0};
            if (automatic) current.mode=RGB_OFF;
            automatic=false;
            portENTER_CRITICAL(&status_lock);
            published_rule=rule;
            automation_fires=0;
            automation_display_queued=false;
            portEXIT_CRITICAL(&status_lock);
        }
        const bool manual=requests && xQueueReceive(requests,&current,0)==pdTRUE;
        if (manual) { started=now; automatic=false; }
        if (rule.trigger && now-last_evaluated>=250) {
            last_evaluated=now;
            bool display_queued;
            if (evaluate(&rule,&edge,now,&display_queued)) {
                if (requests && !manual && (current.mode==RGB_OFF || automatic || now-started>=(uint64_t)current.seconds*1000)) {
                    current=rule.rgb;
                    started=now;
                    automatic=true;
                }
                portENTER_CRITICAL(&status_lock);
                ++automation_fires;
                automation_display_queued=display_queued;
                portEXIT_CRITICAL(&status_lock);
            }
        }
        uint8_t duty[3];
        if (current.mode==RGB_MIRROR && !display_master_color(current.color)) memset(current.color,0,3);
        bool on=rgb_render(&current,now-started,duty);
        bool error=false;
        if (on && !setup) { setup=install(); error=!setup; }
        if (on && setup) {
            for (unsigned i=0;i<3;++i) {
                if (ledc_set_duty(LEDC_LOW_SPEED_MODE,i,duty[i])!=ESP_OK ||
                    ledc_update_duty(LEDC_LOW_SPEED_MODE,i)!=ESP_OK) { error=true; break; }
            }
        }
        if ((!on || error) && setup) { shutdown(3); setup=false; }
        if (error || !on) { current.mode=RGB_OFF; on=false; memset(duty,0,sizeof(duty)); }
        portENTER_CRITICAL(&status_lock);
        active=on; fault=error; memcpy(commanded,duty,sizeof(commanded));
        portEXIT_CRITICAL(&status_lock);
    }
}

esp_err_t rgb_light_start(void)
{
#ifdef TOTET_HAS_HW479
    requests=xQueueCreate(1,sizeof(rgb_request_t));
    if (!requests) return ESP_ERR_NO_MEM;
#endif
    rules=xQueueCreate(1,sizeof(automation_rule_t));
    if (rules && xTaskCreate(rgb_task,"totet_rgb",3072,NULL,2,&worker)==pdPASS) return ESP_OK;
    if (requests) vQueueDelete(requests);
    if (rules) vQueueDelete(rules);
    requests=NULL;
    rules=NULL;
    return ESP_ERR_NO_MEM;
}

esp_err_t rgb_light_request(const rgb_request_t *req)
{
    if (!requests) return ESP_ERR_INVALID_STATE;
    if (!rgb_request_valid(req)) return ESP_ERR_INVALID_ARG;
    if (xQueueOverwrite(requests,req)!=pdTRUE) return ESP_FAIL;
    xTaskNotifyGive(worker);
    return ESP_OK;
}

esp_err_t automation_request(const automation_rule_t *rule)
{
    if (!rules) return ESP_ERR_INVALID_STATE;
    if (!automation_rule_valid(rule)) return ESP_ERR_INVALID_ARG;
    if (xQueueOverwrite(rules,rule)!=pdTRUE) return ESP_FAIL;
    xTaskNotifyGive(worker);
    return ESP_OK;
}

cJSON *automation_status(void)
{
    portENTER_CRITICAL(&status_lock);
    const automation_rule_t rule=published_rule;
    const uint32_t fires=automation_fires;
    const bool display_queued=automation_display_queued;
    portEXIT_CRITICAL(&status_lock);
    cJSON *status=cJSON_CreateObject();
    if (!status) return NULL;
    cJSON_AddBoolToObject(status,"available",rules!=NULL);
    cJSON_AddNumberToObject(status,"trigger",rule.trigger);
    cJSON_AddNumberToObject(status,"fires",fires);
    cJSON_AddBoolToObject(status,"display_queued",display_queued);
    return status;
}

cJSON *rgb_light_status(void)
{
    portENTER_CRITICAL(&status_lock);
    const bool running=active, error=fault;
    uint8_t duty[3]; memcpy(duty,commanded,sizeof(duty));
    portEXIT_CRITICAL(&status_lock);
    cJSON *root=cJSON_CreateObject();
    if (!root) return NULL;
    cJSON_AddBoolToObject(root,"available",requests!=NULL);
    cJSON_AddBoolToObject(root,"active",running);
    cJSON_AddBoolToObject(root,"fault",error);
    cJSON_AddBoolToObject(root,"module_verified",false);
    cJSON *values=cJSON_AddArrayToObject(root,"pwm");
    for (unsigned k=0;k<3;++k) cJSON_AddItemToArray(values,cJSON_CreateNumber(duty[k]));
    return root;
}

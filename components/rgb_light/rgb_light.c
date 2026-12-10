#include "rgb_light.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <string.h>

static const int pins[]={8,9,10};
static QueueHandle_t requests;
static portMUX_TYPE status_lock=portMUX_INITIALIZER_UNLOCKED;
static bool active, fault;
static uint8_t commanded[3];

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
    uint64_t started=0;
    bool setup=false;
    for (;;) {
        const bool changed=xQueueReceive(requests,&current,setup ? pdMS_TO_TICKS(50) : portMAX_DELAY)==pdTRUE;
        const uint64_t now=(uint64_t)esp_timer_get_time()/1000;
        if (changed) started=now;
        uint8_t duty[3];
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
    requests=xQueueCreate(1,sizeof(rgb_request_t));
    if (!requests) return ESP_ERR_NO_MEM;
    if (xTaskCreate(rgb_task,"totet_rgb",2560,NULL,2,NULL)==pdPASS) return ESP_OK;
    vQueueDelete(requests);
    requests=NULL;
    return ESP_ERR_NO_MEM;
}

esp_err_t rgb_light_request(const rgb_request_t *req)
{
    if (!requests) return ESP_ERR_INVALID_STATE;
    if (!rgb_request_valid(req)) return ESP_ERR_INVALID_ARG;
    return xQueueOverwrite(requests,req)==pdTRUE ? ESP_OK : ESP_FAIL;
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

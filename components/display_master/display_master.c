#include "display_master.h"
#include "iot_link.h"
#include "dns_service.h"
#include "driver/uart.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "wifi_manager.h"
#include <string.h>
#include <time.h>

enum { DisplayPort=UART_NUM_1, TxPin=17, RxPin=18, Heartbeat=2000, OfflineAfter=6500, RetryMs=450 };

typedef struct {
    bool online, state_received, clock, pending;
    uint8_t key, mapping[16], pixels[32];
    bool long_press;
    const char *result;
    uint32_t capabilities;
    display_settings_t settings;
    uint8_t render[DISPLAY_RENDER_BYTES];
    uint64_t rendered_at;
    uint64_t sampled_at,requested_at,uart_ms;
    iot_sample_t sample;
} display_snapshot_t;

static portMUX_TYPE state_lock=portMUX_INITIALIZER_UNLOCKED;
static display_snapshot_t snapshot={.key=0xff,.result="idle"};
static QueueHandle_t commands;

static uint64_t now_ms(void) { return (uint64_t)esp_timer_get_time()/1000; }

static void send(const totet_uart_frame_t *frame)
{
    uint8_t wire[TOTET_UART_WIRE_CAP];
    const size_t bytes=totet_uart_encode(frame,wire,sizeof(wire));
    if (bytes) (void)uart_write_bytes(DisplayPort,wire,bytes);
}

static void send_data(uint32_t boot,uint16_t *seq,uint8_t kind,const uint8_t *data,uint8_t length)
{
    totet_uart_frame_t f={.boot_id=boot,.sequence=++*seq,.type=kind,.length=length};
    if (length) memcpy(f.payload,data,length);
    send(&f);
}

static void result(const char *value)
{
    portENTER_CRITICAL(&state_lock);
    snapshot.pending=false;
    snapshot.result=value;
    portEXIT_CRITICAL(&state_lock);
}

static void receive(const totet_uart_frame_t *f,display_replay_t *peer,uint64_t *seen,totet_uart_frame_t *pending)
{
    if (f->type==TOTET_UART_DEVICE_INFO && f->length==5) {
        const uint32_t old=peer->peer;
        if (!display_hello(peer,f->boot_id,f->payload[0],DISPLAY_ROLE_SLAVE)) return;
        if (old && old!=f->boot_id && pending->type) { pending->type=0; result("reconnected"); }
        portENTER_CRITICAL(&state_lock);
        snapshot.capabilities=display_read_u32(f->payload+1);
        snapshot.online=true;
        if (old!=f->boot_id) { snapshot.key=0xff; snapshot.state_received=false; snapshot.rendered_at=0; snapshot.sampled_at=0; }
        portEXIT_CRITICAL(&state_lock);
        *seen=now_ms();
        return;
    }
    if (display_accept(peer,f->boot_id,f->sequence)!=DISPLAY_NEW) return;
    *seen=now_ms();
    if ((f->type==TOTET_UART_ACK || f->type==TOTET_UART_NACK) && f->length==2 && pending->type &&
        pending->sequence==((uint16_t)f->payload[0]<<8 | f->payload[1])) {
        pending->type=0;
        result(f->type==TOTET_UART_ACK?"applied":"rejected");
        return;
    }
    if (f->type==TOTET_UART_IOT_SAMPLE) {
        iot_sample_t value;
        if (!iot_sample_decode(f->payload,f->length,&value)) return;
        portENTER_CRITICAL(&state_lock);
        if (snapshot.requested_at && *seen>=snapshot.requested_at && *seen-snapshot.requested_at<1000)
            snapshot.uart_ms=*seen-snapshot.requested_at;
        snapshot.requested_at=0;
        if (snapshot.capabilities & IOT_CAPABILITY) { snapshot.sample=value; snapshot.sampled_at=*seen; }
        portEXIT_CRITICAL(&state_lock);
    } else if (f->type==TOTET_UART_KEY_EVENT && f->length==2 && f->payload[0]<16 && f->payload[1]<=1) {
        portENTER_CRITICAL(&state_lock);
        snapshot.key=f->payload[0]; snapshot.long_press=f->payload[1];
        portEXIT_CRITICAL(&state_lock);
    } else if (f->type==TOTET_UART_DISPLAY_RENDER && f->length==DISPLAY_RENDER_BYTES) {
        const uint8_t *b=f->payload;
        if (b[12]>=DISPLAY_MODE_COUNT || b[13]>6 || b[21]>7 || !display_validate_orientation(b+14)) return;
        portENTER_CRITICAL(&state_lock);
        memcpy(snapshot.render,b,sizeof(snapshot.render));
        snapshot.rendered_at=*seen;
        portEXIT_CRITICAL(&state_lock);
    } else if (f->type==TOTET_UART_STATE_REPORT && f->length>=57 && f->length<=57+DISPLAY_TEXT_CAP) {
        const uint8_t *b=f->payload;
        if (b[4]>=DISPLAY_MODE_COUNT || b[5]>15 || !b[6] || b[6]>10 || b[7]>1 || b[8]>1) return;
        display_settings_t next={.revision=display_read_u32(b),.mode=b[4],.brightness=b[5],.speed=b[6],.power=b[7]};
        for (unsigned i=57;i<f->length;++i) if (b[i]<32 || b[i]>126) return;
        memcpy(next.text,b+57,f->length-57);
        portENTER_CRITICAL(&state_lock);
        snapshot.settings=next; snapshot.clock=b[8];
        snapshot.state_received=true;
        memcpy(snapshot.mapping,b+9,16); memcpy(snapshot.pixels,b+25,32);
        portEXIT_CRITICAL(&state_lock);
    }
}

static void transport(void *context)
{
    const uint32_t boot=esp_random()|1u;
    uint16_t sequence=0;
    uint64_t last_tick=0, last_seen=0, last_send=0;
    uint64_t last_iot=0;
    unsigned retries=0;
    totet_uart_frame_t pending={0};
    totet_uart_reader_t rx={0};
    display_replay_t peer={0};
    for (;;) {
        uint8_t bytes[96];
        const int count=uart_read_bytes(DisplayPort,bytes,sizeof(bytes),pdMS_TO_TICKS(30));
        for (int i=0;i<count;++i) {
            totet_uart_frame_t frame;
            if (totet_uart_read(&rx,bytes[i],&frame)==TOTET_UART_FRAME) receive(&frame,&peer,&last_seen,&pending);
        }
        const uint64_t now=now_ms();
        const bool online=peer.peer && now-last_seen<OfflineAfter;
        if (!online && peer.peer) {
            peer=(display_replay_t){0};
            portENTER_CRITICAL(&state_lock);
            snapshot.online=false;
            snapshot.state_received=false;
            portEXIT_CRITICAL(&state_lock);
            totet_uart_frame_t discarded;
            if (pending.type || xQueueReceive(commands,&discarded,0)==pdTRUE) result("disconnected");
            pending.type=0;
        }
        if (online && !pending.type && xQueueReceive(commands,&pending,0)==pdTRUE) {
            pending.boot_id=boot; pending.sequence=++sequence;
            last_send=now; retries=0; send(&pending);
        }
        if (pending.type) {
            if (now-last_send>=RetryMs) {
                if (retries==2) { pending.type=0; result("timeout"); }
                else { ++retries; last_send=now; send(&pending); }
            }
            continue;
        }
        if (online && now-last_iot>=1000) {
            last_iot=now;
            portENTER_CRITICAL(&state_lock);
            const uint32_t caps=snapshot.capabilities;
            snapshot.requested_at=now;
            portEXIT_CRITICAL(&state_lock);
            const uint8_t version=(caps & IOT_CONTROL_CAPABILITY) ? IOT_EXTENDED_VERSION : IOT_SAMPLE_VERSION;
            if (caps & IOT_CAPABILITY) send_data(boot,&sequence,TOTET_UART_IOT_REQUEST,&version,1);
        }
        if (now-last_tick<Heartbeat) continue;
        last_tick=now;
        if (!online) {
            const uint8_t role=DISPLAY_ROLE_MASTER;
            send_data(boot,&sequence,TOTET_UART_HELLO,&role,1);
            continue;
        }
        send_data(boot,&sequence,TOTET_UART_HEARTBEAT,NULL,0);
        portENTER_CRITICAL(&state_lock);
        const bool request_state=!snapshot.state_received;
        portEXIT_CRITICAL(&state_lock);
        if (request_state) send_data(boot,&sequence,TOTET_UART_GET_STATE,NULL,0);
        wifi_dns_network_t network;
        uint32_t total, blocked;
        if (wifi_dns_network(&network) && dns_service_totals(&total,&blocked)) {
            uint8_t stats[12];
            display_write_u32(stats,total); display_write_u32(stats+4,blocked);
            memcpy(stats+8,&network.address,4);
            send_data(boot,&sequence,TOTET_UART_DNS_STATS,stats,sizeof(stats));
        }
        const time_t utc=time(NULL);
        if (utc>=1704067200 && (uint64_t)utc<=UINT32_MAX) {
            uint8_t epoch[4]; display_write_u32(epoch,(uint32_t)utc);
            send_data(boot,&sequence,TOTET_UART_TIME_SYNC,epoch,sizeof(epoch));
        }
    }
}

cJSON *display_master_iot(void)
{
    portENTER_CRITICAL(&state_lock);
    const display_snapshot_t state=snapshot;
    portEXIT_CRITICAL(&state_lock);
    cJSON *root=cJSON_CreateObject();
    if (!root) return NULL;
    const bool supported=state.online && (state.capabilities&IOT_CAPABILITY);
    const uint64_t age=now_ms()-state.sampled_at;
    cJSON_AddBoolToObject(root,"online",state.online);
    cJSON_AddBoolToObject(root,"supported",supported);
    cJSON_AddBoolToObject(root,"control",supported && (state.capabilities&IOT_CONTROL_CAPABILITY));
    cJSON_AddBoolToObject(root,"fresh",supported && state.sampled_at && age<3500);
    if (!supported || !state.sampled_at) return root;
    const iot_sample_t *s=&state.sample;
    cJSON_AddNumberToObject(root,"age_ms",age);
    cJSON_AddNumberToObject(root,"period_ms",1000);
    const char *names[]={"joystick","environment","color"};
    const char *states[]={"disabled","unverified","ready","stale","error"};
    cJSON *items[3];
    for (unsigned i=0;i<3;++i) {
        items[i]=cJSON_AddObjectToObject(root,names[i]);
        const unsigned status=(age>=3500 && s->state[i]!=IOT_DISABLED) ? IOT_STALE : s->state[i];
        cJSON_AddStringToObject(items[i],"state",states[status]);
        cJSON_AddNumberToObject(items[i],"error",s->errors[i]);
    }
    if (age>=3500) return root;
    cJSON *game=cJSON_AddObjectToObject(root,"game");
    cJSON_AddNumberToObject(game,"state",s->game_state);
    cJSON_AddNumberToObject(game,"kind",s->game_kind);
    cJSON_AddNumberToObject(game,"score",s->game_score);
    cJSON_AddNumberToObject(game,"trail_high",s->game_high[0]);
    cJSON_AddNumberToObject(game,"loop_high",s->game_high[1]);
    if (s->state[0]==IOT_UNVERIFIED || (s->valid&IOT_JOYSTICK)) {
        cJSON_AddNumberToObject(items[0],"raw_x",s->raw_x);
        cJSON_AddNumberToObject(items[0],"raw_y",s->raw_y);
        cJSON_AddNumberToObject(items[0],"x",s->x);
        cJSON_AddNumberToObject(items[0],"y",s->y);
        cJSON_AddNumberToObject(items[0],"direction",s->direction);
        cJSON_AddBoolToObject(items[0],"switch_enabled",s->enabled&IOT_SWITCH);
        cJSON_AddNumberToObject(items[0],"button_sequence",s->button_sequence);
        cJSON_AddNumberToObject(items[0],"button_event",s->button_event);
    }
    if (s->valid&IOT_ENVIRONMENT) {
        cJSON_AddNumberToObject(items[1],"temperature_c",s->temperature_tenths/10.0);
        cJSON_AddNumberToObject(items[1],"humidity_pct",s->humidity_tenths/10.0);
        cJSON_AddNumberToObject(items[1],"sample_age_ms",s->environment_age_ms+age);
        cJSON_AddNumberToObject(items[1],"sample_id_ms",s->environment_uptime_ms);
    }
    if (s->valid&IOT_COLOR) {
        const char *channels[]={"red_hz","green_hz","blue_hz","clear_hz"};
        for (unsigned i=0;i<4;++i) cJSON_AddNumberToObject(items[2],channels[i],s->hz[i]);
        cJSON_AddNumberToObject(items[2],"sample_age_ms",s->color_age_ms+age);
        cJSON_AddBoolToObject(items[2],"calibrated",s->color_calibrated);
        if (s->color_calibrated) {
            cJSON_AddNumberToObject(items[2],"r",s->rgb[0]);
            cJSON_AddNumberToObject(items[2],"g",s->rgb[1]);
            cJSON_AddNumberToObject(items[2],"b",s->rgb[2]);
            cJSON_AddStringToObject(items[2],"name",iot_color_label(s->rgb));
        }
    }
    return root;
}

bool display_master_color(uint8_t rgb[3])
{
    iot_sample_t latest;
    const bool valid=display_master_sample(&latest) && (latest.valid&IOT_COLOR) && latest.color_calibrated;
    if (valid) memcpy(rgb,latest.rgb,3);
    return valid;
}

bool display_master_sample(iot_sample_t *latest)
{
    portENTER_CRITICAL(&state_lock);
    const uint64_t age=now_ms()-snapshot.sampled_at;
    const bool valid=snapshot.online && snapshot.sampled_at && age<2400;
    if (valid) *latest=snapshot.sample;
    portEXIT_CRITICAL(&state_lock);
    if (valid) {
        if (age+latest->environment_age_ms>=5000) latest->valid &= ~IOT_ENVIRONMENT;
        if (latest->color_age_ms>=950 || age+latest->color_age_ms>=2400) latest->valid &= ~IOT_COLOR;
    }
    return valid;
}

esp_err_t display_master_start(void)
{
    uart_config_t config={.baud_rate=115200,.data_bits=UART_DATA_8_BITS,.parity=UART_PARITY_DISABLE,
                          .stop_bits=UART_STOP_BITS_1,.flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
    esp_err_t status=uart_param_config(DisplayPort,&config);
    if (status!=ESP_OK) return status;
    status=uart_set_pin(DisplayPort,TxPin,RxPin,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE);
    if (status!=ESP_OK) return status;
    status=uart_driver_install(DisplayPort,512,512,0,NULL,0);
    if (status!=ESP_OK) return status;
    commands=xQueueCreate(1,sizeof(totet_uart_frame_t));
    if (commands && xTaskCreate(transport,"display_uart",4200,NULL,3,NULL)==pdPASS) return ESP_OK;
    if (commands) vQueueDelete(commands);
    commands=NULL;
    uart_driver_delete(DisplayPort);
    return ESP_ERR_NO_MEM;
}

esp_err_t display_master_queue(uint8_t type,const uint8_t *data,size_t length)
{
    display_settings_t validate={0};
    if (type==TOTET_UART_CONFIG_UPDATE) {
        if (!display_validate_config(data,length)) return ESP_ERR_INVALID_ARG;
    } else if (type==TOTET_UART_GAME_COMMAND) {
        if (!iot_game_command_valid(data,length)) return ESP_ERR_INVALID_ARG;
    } else if (type==TOTET_UART_IOT_CONFIG) {
        if (!iot_config_valid(data,length)) return ESP_ERR_INVALID_ARG;
    } else if (!display_apply(&validate,type,data,length)) return ESP_ERR_INVALID_ARG;
    if (!commands) return ESP_ERR_INVALID_STATE;
    totet_uart_frame_t f={.type=type,.length=length};
    memcpy(f.payload,data,length);
    portENTER_CRITICAL(&state_lock);
    const bool studio=type==TOTET_UART_CONFIG_UPDATE && data[0]>=DISPLAY_STUDIO_SETTINGS;
    const bool extended_game=type==TOTET_UART_GAME_COMMAND && data[0]>=IOT_GAME_PADDLE;
    const bool ready=snapshot.online && snapshot.state_received && !snapshot.pending &&
        (!studio || (snapshot.capabilities & DISPLAY_CAP_STUDIO)) &&
        ((type!=TOTET_UART_IOT_CONFIG && !extended_game) || (snapshot.capabilities & IOT_CONTROL_CAPABILITY)) &&
        (type!=TOTET_UART_GAME_COMMAND || (snapshot.capabilities & IOT_CAPABILITY));
    if (ready) { snapshot.pending=true; snapshot.result="pending"; }
    portEXIT_CRITICAL(&state_lock);
    if (!ready) return ESP_ERR_INVALID_STATE;
    if (xQueueSend(commands,&f,0)==pdPASS) return ESP_OK;
    result("busy");
    return ESP_ERR_INVALID_STATE;
}

cJSON *display_master_status(void)
{
    portENTER_CRITICAL(&state_lock);
    const display_snapshot_t s=snapshot;
    portEXIT_CRITICAL(&state_lock);
    cJSON *json=cJSON_CreateObject();
    if (!json) return NULL;
    cJSON_AddBoolToObject(json,"online",s.online && s.state_received);
    cJSON_AddStringToObject(json,"result",s.result);
    if (!s.online || !s.state_received) return json;
    cJSON_AddBoolToObject(json,"pending",s.pending);
    cJSON_AddNumberToObject(json,"capabilities",s.capabilities);
    if(s.online && s.uart_ms && now_ms()-s.sampled_at<2400)cJSON_AddNumberToObject(json,"sample_rtt_ms",s.uart_ms);
    cJSON_AddNumberToObject(json,"revision",s.settings.revision);
    cJSON_AddNumberToObject(json,"mode",s.settings.mode);
    cJSON_AddNumberToObject(json,"brightness",s.settings.brightness);
    cJSON_AddNumberToObject(json,"speed",s.settings.speed);
    cJSON_AddBoolToObject(json,"power",s.settings.power);
    cJSON_AddStringToObject(json,"text",s.settings.text);
    cJSON_AddStringToObject(json,"time_source",s.clock?"master_ntp":"unknown");
    cJSON *mapping=cJSON_AddArrayToObject(json,"mapping");
    for (unsigned i=0;i<16;++i) cJSON_AddItemToArray(mapping,cJSON_CreateNumber(s.mapping[i]));
    cJSON *pixels=cJSON_AddArrayToObject(json,"pixels");
    for (unsigned i=0;i<32;++i) cJSON_AddItemToArray(pixels,cJSON_CreateNumber(s.pixels[i]));
    const uint64_t age=now_ms()-s.rendered_at;
    if ((s.capabilities & DISPLAY_CAP_STUDIO) && s.rendered_at && age<2500 &&
        display_read_u32(s.render)==s.settings.revision) {
        const uint8_t *b=s.render;
        cJSON *render=cJSON_AddObjectToObject(json,"render");
        cJSON_AddNumberToObject(render,"mode",b[12]);
        cJSON_AddNumberToObject(render,"diagnostic",b[13]);
        cJSON_AddNumberToObject(render,"sample_age_ms",age);
        cJSON_AddBoolToObject(render,"power",b[21]&1);
        cJSON_AddStringToObject(render,"storage",!(b[21]&2) ? "unavailable" : (b[21]&4) ? "pending" : "saved");
        const uint32_t utc=display_read_u32(b+4);
        if (utc) {
            cJSON_AddNumberToObject(render,"utc_epoch",utc);
            cJSON_AddNumberToObject(render,"sync_age_ms",display_read_u32(b+8));
        }
        cJSON *orientation=cJSON_AddArrayToObject(render,"orientation");
        cJSON *columns=cJSON_AddArrayToObject(render,"columns");
        for (unsigned i=14;i<21;++i) cJSON_AddItemToArray(orientation,cJSON_CreateNumber(b[i]));
        for (unsigned i=22;i<DISPLAY_RENDER_BYTES;++i) cJSON_AddItemToArray(columns,cJSON_CreateNumber(b[i]));
    }
    if (s.key<16) {
        cJSON_AddNumberToObject(json,"last_key",s.key+1);
        cJSON_AddBoolToObject(json,"long_press",s.long_press);
    }
    return json;
}
